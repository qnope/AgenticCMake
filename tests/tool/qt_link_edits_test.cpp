#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"
#include "tool/project_tools.h"
#include "tool/project_writer.h"
#include "tool/qt_link_edits.h"
#include "tool/target_tools.h"
#include "vcpkg/manifest_features.h"
#include "vcpkg/vcpkg_manifest.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// A source folder that does not exist: no source of it exists on disk.
const std::filesystem::path NoFolder = "/nonexistent/agentic_cmake_qt_link_edits_test";

using Files = std::map<std::string, std::string, std::less<>>;

const std::string TopLevelHeader = "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n";

const std::string FmtManifest = "{\n  \"dependencies\": [\n    \"fmt\"\n  ]\n}\n";

std::string manifest_text(const vcpkg::ManifestResult& result) {
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or("");
}

// The manifest where `qtbase` holds the features `widgets` and `network`.
std::string qt_manifest() { return manifest_text(vcpkg::add_port_features(FmtManifest, "qtbase", {"widgets", "network"})); }

SettingValue value(std::string text, Visibility visibility, int line) {
    return {.value = std::move(text), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = line}};
}

// `app` and `core` in the top-level file, with no link.
Files plain_files() {
    return {{"CMakeLists.txt", TopLevelHeader + "\n"
                                                "add_executable(app)\n"
                                                "target_sources(app PRIVATE main.cpp)\n"
                                                "\n"
                                                "add_library(core STATIC)\n"
                                                "target_sources(core PRIVATE core.cpp)\n"},
            {"vcpkg.json", FmtManifest}};
}

Project plain_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 4,
               .editable = true};
    app.declared.sources = {value("main.cpp", Visibility::Private, 5)};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 7,
                .editable = true};
    core.declared.sources = {value("core.cpp", Visibility::Private, 8)};
    return Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, core}};
}

// `app` links `Qt6::Widgets Qt6::Network`, `core` links `Qt6::Widgets` and `fmt::fmt`; `qtbase` with the
// features `widgets` and `network` in vcpkg.json.
Files qt_files(std::string find_qt = "find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n") {
    return {{"CMakeLists.txt", TopLevelHeader + find_qt +
                                   "find_package(fmt CONFIG REQUIRED)\n"
                                   "\n"
                                   "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "target_link_libraries(app PRIVATE Qt6::Widgets Qt6::Network)\n"
                                   "\n"
                                   "add_library(core STATIC)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "target_link_libraries(core PUBLIC Qt6::Widgets fmt::fmt)\n"},
            {"vcpkg.json", qt_manifest()}};
}

Project qt_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 6,
               .editable = true};
    app.declared.sources = {value("main.cpp", Visibility::Private, 7)};
    app.declared.links = {value("Qt6::Widgets", Visibility::Private, 8),
                          value("Qt6::Network", Visibility::Private, 8)};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 10,
                .editable = true};
    core.declared.sources = {value("core.cpp", Visibility::Private, 11)};
    core.declared.links = {value("Qt6::Widgets", Visibility::Public, 12), value("fmt::fmt", Visibility::Public, 12)};
    return Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, core}};
}

PendingProject pending_of(Project project) { return {.source_folder = NoFolder, .project = std::move(project)}; }

PendingProject edited(const EditResult& result) {
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or(PendingProject{});
}

ReadFile reader(Files files) {
    return [files = std::move(files)](const std::string& path) -> std::optional<std::string> {
        const auto found = files.find(path);
        return found == files.end() ? std::nullopt : std::optional{found->second};
    };
}

// The new text of each file that the pending project changes, by path.
Files written_files(const Project& loaded, const PendingProject& pending, Files files) {
    const auto changes = project_changes(loaded, pending, reader(std::move(files)));
    EXPECT_TRUE(changes.has_value()) << changes.error();
    Files result;
    for (const auto& change : changes.value_or(std::vector<FileChange>{})) {
        result[change.path] = change.new_text;
    }
    return result;
}

std::vector<std::string> links_of(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> values;
    for (const auto& link : pending.project.find_target(name).value_or(Target{}).declared.links) {
        values.push_back(link.value);
    }
    return values;
}

PendingProject linked(const std::vector<std::string>& modules, bool add_to_vcpkg,
                      Visibility visibility = Visibility::Private) {
    return edited(link_qt_modules(pending_of(plain_project()), "app", modules, visibility, add_to_vcpkg));
}

// The pending project of qt_project() where `target` no longer links `link`.
PendingProject unlinked(PendingProject pending, std::string_view target, std::string_view link) {
    const auto links = links_of(pending, target);
    const auto index = static_cast<std::size_t>(std::ranges::find(links, link) - links.begin());
    return edited(remove_value(pending, target, SettingCategory::Links, index));
}

}  // namespace

TEST(QtLinkEdits, LinkingWritesOneLinkCallAndTheComponents) {
    const auto pending = linked({"Widgets", "Network"}, false, Visibility::Public);

    EXPECT_EQ(links_of(pending, "app"), (std::vector<std::string>{"Qt6::Widgets", "Qt6::Network"}));
    EXPECT_TRUE(pending.changed_targets.contains("app"));
    const auto top = written_files(plain_project(), pending, plain_files()).at("CMakeLists.txt");
    EXPECT_EQ(top, TopLevelHeader + "find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"
                                    "\n"
                                    "add_executable(app)\n"
                                    "target_sources(app PRIVATE main.cpp)\n"
                                    "target_link_libraries(app\n"
                                    "    PUBLIC\n"
                                    "        Qt6::Widgets\n"
                                    "        Qt6::Network\n"
                                    ")\n"
                                    "\n"
                                    "add_library(core STATIC)\n"
                                    "target_sources(core PRIVATE core.cpp)\n");
}

TEST(QtLinkEdits, ModuleAlreadyLinkedIsNotLinkedAgain) {
    auto pending = linked({"Widgets"}, false);

    pending = edited(link_qt_modules(pending, "app", {"Widgets", "Network"}, Visibility::Public, false));

    EXPECT_EQ(links_of(pending, "app"), (std::vector<std::string>{"Qt6::Widgets", "Qt6::Network"}));
    const auto top = written_files(plain_project(), pending, plain_files()).at("CMakeLists.txt");
    EXPECT_TRUE(top.contains("find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"));
}

TEST(QtLinkEdits, LinkingIsOneEditWithOneUndo) {
    CommandStack stack;
    EditSession session{stack, pending_of(plain_project())};
    TargetTools tools{session};

    ASSERT_TRUE(tools.link_qt_modules("app", {"Widgets", "Network"}, Visibility::Private, true).has_value());
    EXPECT_EQ(links_of(session.pending(), "app").size(), 2U);

    stack.undo();
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(session.pending().project, plain_project());
    EXPECT_TRUE(written_files(plain_project(), session.pending(), plain_files()).empty());
}

TEST(QtLinkEdits, WithoutAddToVcpkgTheManifestIsUnchanged) {
    const auto files = written_files(plain_project(), linked({"Widgets", "Svg"}, false), plain_files());

    EXPECT_FALSE(files.contains("vcpkg.json"));
}

TEST(QtLinkEdits, WithAddToVcpkgQtbaseGetsTheFeaturesAndSvgAddsQtsvg) {
    const auto files = written_files(plain_project(), linked({"Widgets", "Network", "Svg"}, true), plain_files());

    const auto expected =
        manifest_text(vcpkg::add_port_features(qt_manifest(), "qtsvg", {}));
    EXPECT_EQ(files.at("vcpkg.json"), expected);
}

TEST(QtLinkEdits, RemovingTheLastLinkOfAModuleRemovesItsComponentAndFeature) {
    const auto pending = unlinked(pending_of(qt_project()), "app", "Qt6::Network");

    const auto files = written_files(qt_project(), pending, qt_files());

    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Widgets)\n"));
    EXPECT_EQ(files.at("vcpkg.json"), manifest_text(vcpkg::remove_port_features(qt_manifest(), "qtbase", {"network"})));
    EXPECT_TRUE(files.at("vcpkg.json").contains("qtbase"));
}

TEST(QtLinkEdits, ModuleStillLinkedByAnotherTargetKeepsItsComponent) {
    const auto pending = unlinked(pending_of(qt_project()), "app", "Qt6::Widgets");

    const auto files = written_files(qt_project(), pending, qt_files());

    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"));
    EXPECT_FALSE(files.contains("vcpkg.json"));
}

TEST(QtLinkEdits, RemovingTheLastQtLinkRemovesTheCallAndQtbase) {
    auto pending = unlinked(pending_of(qt_project()), "app", "Qt6::Network");
    pending = unlinked(pending, "app", "Qt6::Widgets");
    pending = unlinked(pending, "core", "Qt6::Widgets");

    const auto files = written_files(qt_project(), pending, qt_files());

    EXPECT_FALSE(files.at("CMakeLists.txt").contains("Qt6"));
    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(fmt CONFIG REQUIRED)\n"));
    EXPECT_EQ(files.at("vcpkg.json"), FmtManifest);
}

TEST(QtLinkEdits, RemovingTheLastQtLinkKeepsAComponentThatNoTargetLinked) {
    auto pending = unlinked(pending_of(qt_project()), "app", "Qt6::Network");
    pending = unlinked(pending, "app", "Qt6::Widgets");
    pending = unlinked(pending, "core", "Qt6::Widgets");

    const auto files =
        written_files(qt_project(), pending, qt_files("find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)\n"));

    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Core)\n"));
}

TEST(QtLinkEdits, PortNotInTheManifestChangesNothing) {
    auto files = qt_files();
    files["vcpkg.json"] = FmtManifest;

    const auto written = written_files(qt_project(), unlinked(pending_of(qt_project()), "app", "Qt6::Network"), files);

    EXPECT_FALSE(written.contains("vcpkg.json"));
}

TEST(QtLinkEdits, RemovingTheLastLinkOfAPackageKeepsTheQtFindPackage) {
    const auto pending = unlinked(pending_of(qt_project()), "core", "fmt::fmt");

    const auto files = written_files(qt_project(), pending, qt_files());

    EXPECT_FALSE(files.at("CMakeLists.txt").contains("find_package(fmt"));
    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"));
    EXPECT_EQ(files.at("vcpkg.json"), manifest_text(vcpkg::remove_port(qt_manifest(), "fmt")));
}

namespace {

using agentic_cmake::tool::project_tools_test::Calls;
using agentic_cmake::tool::project_tools_test::MemoryPresets;

struct QtLinkProjectToolsTest : ::testing::Test {
    MemoryPresets presets;
    Calls calls;
    ProjectTools tools{calls.callbacks(), presets.factory()};
};

}  // namespace

TEST_F(QtLinkProjectToolsTest, AcceptanceLinkWidgetsAndNetworkWithVcpkg) {
    tools.loaded({.project = plain_project(), .source_folder = NoFolder});

    ASSERT_TRUE(tools.link_qt_modules("app", {"Widgets", "Network"}, Visibility::Private, true).has_value());

    const auto pending = tools.project().value();
    const auto files = written_files(plain_project(), pending, plain_files());
    EXPECT_EQ(links_of(pending, "app"), (std::vector<std::string>{"Qt6::Widgets", "Qt6::Network"}));
    EXPECT_TRUE(files.at("CMakeLists.txt").contains("        Qt6::Widgets\n        Qt6::Network\n"));
    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"));
    EXPECT_EQ(files.at("vcpkg.json"), qt_manifest());
}

TEST_F(QtLinkProjectToolsTest, AcceptanceRemoveNetworkThenWidgets) {
    tools.loaded({.project = qt_project(), .source_folder = NoFolder});
    ASSERT_TRUE(tools.remove_value("app", SettingCategory::Links, 1).has_value());

    auto files = written_files(qt_project(), tools.project().value(), qt_files());
    EXPECT_TRUE(files.at("CMakeLists.txt").contains("find_package(Qt6 REQUIRED COMPONENTS Widgets)\n"));
    EXPECT_FALSE(files.at("vcpkg.json").contains("network"));

    ASSERT_TRUE(tools.remove_value("app", SettingCategory::Links, 0).has_value());
    ASSERT_TRUE(tools.remove_value("core", SettingCategory::Links, 0).has_value());

    files = written_files(qt_project(), tools.project().value(), qt_files());
    EXPECT_FALSE(files.at("CMakeLists.txt").contains("find_package(Qt6"));
    EXPECT_FALSE(files.at("vcpkg.json").contains("qtbase"));
}

TEST_F(QtLinkProjectToolsTest, RefusedInReadOnlyMode) {
    tools.loaded({.project = plain_project(), .source_folder = NoFolder, .read_only = true});

    EXPECT_FALSE(tools.link_qt_modules("app", {"Widgets"}, Visibility::Private, false).has_value());
    EXPECT_EQ(tools.project().value().project, plain_project());
}
