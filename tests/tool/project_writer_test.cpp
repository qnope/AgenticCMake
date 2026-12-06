#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tool/project_writer.h"
#include "tool/target_structure_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// A source folder that does not exist: no file or subdirectory of it exists on disk.
const std::filesystem::path NoFolder = "/nonexistent/agentic_cmake_project_writer_test";

using Files = std::map<std::string, std::string, std::less<>>;

const Files SampleFiles{
    {"CMakeLists.txt", "cmake_minimum_required(VERSION 4.5)\n"
                       "project(demo LANGUAGES CXX)\n"
                       "find_package(Foo_Bar CONFIG REQUIRED)\n"
                       "\n"
                       "add_library(core STATIC)\n"
                       "target_sources(core PRIVATE core.cpp)\n"
                       "target_link_libraries(core PUBLIC Foo_Bar::Foo_Bar)\n"
                       "\n"
                       "add_subdirectory(app)\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"
                           "target_link_libraries(app PRIVATE core)\n"},
    {"vcpkg.json", "{\n  \"dependencies\": [\n    \"foo-bar\"\n  ]\n}\n"},
};

SettingValue written(std::string value, Visibility visibility, std::string file, int line) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = std::move(file), .line = line}};
}

// The project of SampleFiles: `core` in the top-level directory links the package Foo_Bar, `app` in `app/`
// links `core`.
Project sample_project() {
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 5,
                .editable = true};
    core.declared.sources = {written("core.cpp", Visibility::Private, "CMakeLists.txt", 6)};
    core.declared.links = {written("Foo_Bar::Foo_Bar", Visibility::Public, "CMakeLists.txt", 7)};
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 1,
               .dependencies = {"core"},
               .definition_file = "app/CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.sources = {written("main.cpp", Visibility::Private, "app/CMakeLists.txt", 2)};
    app.declared.links = {written("core", Visibility::Private, "app/CMakeLists.txt", 3)};
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"core"}},
                    Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                   {core, app}};
}

PendingProject sample_pending() { return {.source_folder = NoFolder, .project = sample_project()}; }

std::optional<std::string> read_sample(const std::string& path) {
    const auto found = SampleFiles.find(path);
    return found == SampleFiles.end() ? std::nullopt : std::optional{found->second};
}

PendingProject edited(const EditResult& result) {
    EXPECT_TRUE(result.has_value()) << result.error();
    return *result;
}

std::vector<FileChange> changes_of(const PendingProject& pending) {
    const auto changes = project_changes(sample_project(), pending, read_sample);
    EXPECT_TRUE(changes.has_value()) << changes.error();
    return changes.value_or(std::vector<FileChange>{});
}

std::vector<std::string> paths(const std::vector<FileChange>& changes) {
    std::vector<std::string> result;
    std::ranges::transform(changes, std::back_inserter(result), &FileChange::path);
    return result;
}

const FileChange& change_of(const std::vector<FileChange>& changes, std::string_view path) {
    static const FileChange None{};
    const auto found = std::ranges::find(changes, path, &FileChange::path);
    EXPECT_NE(found, changes.end()) << "no change of " << path;
    return found == changes.end() ? None : *found;
}

const LinkedPackage Fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};

}  // namespace

TEST(ProjectWriter, EditedTargetRewritesItsDefinitionFile) {
    const auto pending = edited(add_value(sample_pending(), "app", SettingCategory::CompileDefinitions, "APP",
                                          Visibility::Private));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].old_text, SampleFiles.at("app/CMakeLists.txt"));
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "target_compile_definitions(app PRIVATE APP)\n"
                                   "target_link_libraries(app PRIVATE core)\n");
}

TEST(ProjectWriter, RenamedTargetRewritesItsCallsAndTheLinksToIt) {
    const auto pending = edited(rename_target(sample_pending(), "core", "base"));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt"}));
    EXPECT_EQ(change_of(changes, "CMakeLists.txt").new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                                             "project(demo LANGUAGES CXX)\n"
                                                             "find_package(Foo_Bar CONFIG REQUIRED)\n"
                                                             "\n"
                                                             "add_library(base STATIC)\n"
                                                             "target_sources(base PRIVATE core.cpp)\n"
                                                             "target_link_libraries(base PUBLIC Foo_Bar::Foo_Bar)\n"
                                                             "\n"
                                                             "add_subdirectory(app)\n");
    EXPECT_EQ(change_of(changes, "app/CMakeLists.txt").new_text, "add_executable(app)\n"
                                                                 "target_sources(app PRIVATE main.cpp)\n"
                                                                 "target_link_libraries(app PRIVATE base)\n");
}

TEST(ProjectWriter, RenamedTargetWithOnlyUnlockedCallsWritesEveryCallUnderTheNewName) {
    const Files files{{"CMakeLists.txt", "add_library(core STATIC)\n"
                                         "target_sources(core PRIVATE core.cpp)\n"
                                         "target_include_directories(core PUBLIC include)\n"
                                         "target_compile_definitions(core PRIVATE \"CORE_VERSION=\\\"1.0\\\"\")\n"
                                         "target_compile_options(core PRIVATE -Wall)\n"
                                         "target_compile_features(core PUBLIC cxx_std_26)\n"}};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
                .definition_line = 1, .editable = true};
    core.declared.sources = {written("core.cpp", Visibility::Private, "CMakeLists.txt", 2)};
    core.declared.include_directories = {written("include", Visibility::Public, "CMakeLists.txt", 3)};
    core.declared.compile_definitions = {
        written("CORE_VERSION=\"1.0\"", Visibility::Private, "CMakeLists.txt", 4)};
    core.declared.compile_options = {written("-Wall", Visibility::Private, "CMakeLists.txt", 5)};
    core.declared.compile_features = {written("cxx_std_26", Visibility::Public, "CMakeLists.txt", 6)};
    const Project loaded{{Directory{.source_path = ".", .targets = {"core"}}}, {core}};
    const auto pending = edited(rename_target({.source_folder = NoFolder, .project = loaded}, "core", "engine"));

    const auto changes = project_changes(loaded, pending, [&](const std::string& path) {
        return files.contains(path) ? std::optional{files.at(path)} : std::nullopt;
    });

    ASSERT_TRUE(changes.has_value()) << changes.error();
    ASSERT_EQ(paths(*changes), std::vector<std::string>{"CMakeLists.txt"});
    const auto& text = changes->front().new_text;
    EXPECT_FALSE(text.contains("(core")) << text;
    for (const auto* call : {"add_library(engine STATIC)", "target_sources(engine PRIVATE core.cpp)",
                             "target_include_directories(engine PUBLIC include)",
                             "target_compile_options(engine PRIVATE -Wall)",
                             "target_compile_features(engine PUBLIC cxx_std_26)"}) {
        EXPECT_TRUE(text.contains(call)) << call << " missing from\n" << text;
    }
    EXPECT_TRUE(text.contains("target_compile_definitions(engine PRIVATE")) << text;
    EXPECT_TRUE(text.contains("CORE_VERSION=")) << text;
}

TEST(ProjectWriter, NewTargetIsAppendedToItsDirectoryFile) {
    const auto pending = edited(create_target(sample_pending(), {.name = "cli", .directory = 1}));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "app/cli.cpp"}));
    EXPECT_EQ(changes[0].new_text, SampleFiles.at("app/CMakeLists.txt") +
                                       "\nadd_executable(cli)\ntarget_sources(cli PRIVATE cli.cpp)\n");
    EXPECT_EQ(change_of(changes, "app/cli.cpp").new_text, "");
}

TEST(ProjectWriter, NewTargetInNewSubdirectoryGivesNewFileAndAddSubdirectory) {
    auto pending = edited(create_target(
        sample_pending(), {.name = "util", .type = TargetType::StaticLibrary, .directory = 1, .subdirectory = "util"}));
    pending = edited(add_value(pending, "util", SettingCategory::CompileFeatures, "cxx_std_26", Visibility::Public));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "app/util/CMakeLists.txt",
                                                        "app/util/util.cpp"}));
    EXPECT_EQ(change_of(changes, "app/CMakeLists.txt").new_text,
              SampleFiles.at("app/CMakeLists.txt") + "\nadd_subdirectory(util)\n");
    const auto& created = change_of(changes, "app/util/CMakeLists.txt");
    EXPECT_EQ(created.old_text, std::nullopt);
    EXPECT_EQ(created.new_text, "add_library(util STATIC)\n"
                                "target_sources(util PRIVATE util.cpp)\n"
                                "target_compile_features(util PUBLIC cxx_std_26)\n");
}

TEST(ProjectWriter, DeletedTargetIsRemovedFromItsFile) {
    const auto pending = edited(delete_target(sample_pending(), "app"));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "");
}

TEST(ProjectWriter, SourceToCreateGivesNewEmptyFile) {
    const auto pending = edited(add_source(sample_pending(), "app", "extra.cpp"));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "app/extra.cpp"}));
    const auto& created = change_of(changes, "app/extra.cpp");
    EXPECT_EQ(created.old_text, std::nullopt);
    EXPECT_EQ(created.new_text, "");
}

TEST(ProjectWriter, PackageLinkedForTheFirstTimeAddsFindPackageAndPort) {
    const auto pending = edited(link_package(sample_pending(), "app", Fmt, Visibility::Private));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt", "vcpkg.json"}));
    EXPECT_EQ(change_of(changes, "CMakeLists.txt").new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                                             "project(demo LANGUAGES CXX)\n"
                                                             "find_package(Foo_Bar CONFIG REQUIRED)\n"
                                                             "find_package(fmt CONFIG REQUIRED)\n"
                                                             "\n"
                                                             "add_library(core STATIC)\n"
                                                             "target_sources(core PRIVATE core.cpp)\n"
                                                             "target_link_libraries(core PUBLIC Foo_Bar::Foo_Bar)\n"
                                                             "\n"
                                                             "add_subdirectory(app)\n");
    EXPECT_EQ(change_of(changes, "vcpkg.json").new_text,
              "{\n  \"dependencies\": [\n    \"foo-bar\",\n    \"fmt\"\n  ]\n}\n");
}

TEST(ProjectWriter, PackageNoLongerLinkedRemovesFindPackageAndPort) {
    const auto pending = edited(remove_value(sample_pending(), "core", SettingCategory::Links, 0));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "vcpkg.json"}));
    EXPECT_EQ(change_of(changes, "CMakeLists.txt").new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                                             "project(demo LANGUAGES CXX)\n"
                                                             "\n"
                                                             "add_library(core STATIC)\n"
                                                             "target_sources(core PRIVATE core.cpp)\n"
                                                             "\n"
                                                             "add_subdirectory(app)\n");
    EXPECT_EQ(change_of(changes, "vcpkg.json").new_text, "{\n  \"dependencies\": []\n}\n");
}

TEST(ProjectWriter, PackageStillLinkedByAnotherImportedTargetIsKept) {
    auto pending = edited(add_value(sample_pending(), "app", SettingCategory::Links, "Foo_Bar::Extra",
                                    Visibility::Private));
    pending = edited(remove_value(pending, "core", SettingCategory::Links, 0));

    const auto changes = changes_of(pending);

    EXPECT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt"}));
    EXPECT_TRUE(change_of(changes, "CMakeLists.txt").new_text.contains("find_package(Foo_Bar CONFIG REQUIRED)"));
}

TEST(ProjectWriter, TwoTargetsOfOneFileGiveOneChange) {
    auto pending = edited(create_target(sample_pending(), {.name = "tool", .directory = 0}));
    pending = edited(add_value(pending, "core", SettingCategory::CompileOptions, "-Wall", Visibility::Private));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "tool.cpp"}));
    EXPECT_EQ(changes[0].new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n"
                                   "find_package(Foo_Bar CONFIG REQUIRED)\n"
                                   "\n"
                                   "add_library(core STATIC)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "target_compile_options(core PRIVATE -Wall)\n"
                                   "target_link_libraries(core PUBLIC Foo_Bar::Foo_Bar)\n"
                                   "\n"
                                   "add_subdirectory(app)\n"
                                   "\n"
                                   "add_executable(tool)\n"
                                   "target_sources(tool PRIVATE tool.cpp)\n");
}

TEST(ProjectWriter, TwoRewrittenTargetsOfOneFileKeepTheirLines) {
    const Files files{{"CMakeLists.txt", "add_library(a STATIC)\n"
                                         "add_library(b STATIC)\n"
                                         "target_sources(a PRIVATE a.cpp)\n"
                                         "target_sources(b PRIVATE b.cpp)\n"}};
    Target a{.name = "a", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
             .definition_line = 1, .editable = true};
    a.declared.sources = {written("a.cpp", Visibility::Private, "CMakeLists.txt", 3)};
    Target b{.name = "b", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
             .definition_line = 2, .editable = true};
    b.declared.sources = {written("b.cpp", Visibility::Private, "CMakeLists.txt", 4)};
    const Project loaded{{Directory{.source_path = ".", .targets = {"a", "b"}}}, {a, b}};
    auto pending = edited(add_value({.source_folder = NoFolder, .project = loaded}, "a",
                                    SettingCategory::CompileDefinitions, "A", Visibility::Private));
    pending = edited(add_value(pending, "b", SettingCategory::CompileDefinitions, "B", Visibility::Private));

    const auto changes = project_changes(loaded, pending, [&](const std::string& path) {
        return files.contains(path) ? std::optional{files.at(path)} : std::nullopt;
    });

    ASSERT_TRUE(changes.has_value()) << changes.error();
    ASSERT_EQ(paths(*changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes->front().new_text, "add_library(a STATIC)\n"
                                         "target_sources(a PRIVATE a.cpp)\n"
                                         "target_compile_definitions(a PRIVATE A)\n"
                                         "add_library(b STATIC)\n"
                                         "target_sources(b PRIVATE b.cpp)\n"
                                         "target_compile_definitions(b PRIVATE B)\n");
}

// fix-change-type-duplicates-target: the writer never writes a second add_* call of a target name in a file.
TEST(ProjectWriter, TargetWrittenTwiceInOneFileIsAnError) {
    const Files files{{"CMakeLists.txt", "add_library(ui SHARED)\n"}};
    const Target ui{.name = "ui", .type = TargetType::SharedLibrary, .definition_file = "CMakeLists.txt",
                    .editable = true};
    const Project loaded{{Directory{.source_path = ".", .targets = {"ui"}}}, {ui}};
    const auto pending = edited(change_type({.source_folder = NoFolder, .project = loaded}, "ui",
                                            TargetType::InterfaceLibrary));

    const auto changes = project_changes(loaded, pending, [&](const std::string& path) {
        return files.contains(path) ? std::optional{files.at(path)} : std::nullopt;
    });

    ASSERT_FALSE(changes.has_value()) << changes->front().new_text;
    EXPECT_TRUE(changes.error().contains("ui")) << changes.error();
}

TEST(ProjectWriter, NoEditGivesNoChange) { EXPECT_EQ(changes_of(sample_pending()), std::vector<FileChange>{}); }

TEST(ProjectWriter, EditUndoneByHandGivesNoChange) {
    auto pending = edited(add_value(sample_pending(), "app", SettingCategory::Sources, "x.cpp", Visibility::Private));
    pending = edited(remove_value(pending, "app", SettingCategory::Sources, 1));
    pending.sources_to_create.clear();

    EXPECT_EQ(changes_of(pending), std::vector<FileChange>{});
}

TEST(ProjectWriter, MalformedManifestIsAnError) {
    const auto pending = edited(link_package(sample_pending(), "app", Fmt, Visibility::Private));

    const auto changes = project_changes(sample_project(), pending, [](const std::string& path) {
        return path == "vcpkg.json" ? std::optional<std::string>{"[not json"} : read_sample(path);
    });

    EXPECT_FALSE(changes.has_value());
}

// A1: link fmt::fmt to app, create tool in a new subdirectory tools, with its missing source tool.cpp.
TEST(ProjectWriter, AcceptanceLinkCreateAndAddSource) {
    auto pending = edited(link_package(sample_pending(), "app", Fmt, Visibility::Private));
    pending = edited(create_target(pending, {.name = "tool", .directory = 0, .subdirectory = "tools"}));
    pending = edited(add_source(pending, "tool", "tool.cpp"));

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt",
                                                        "tools/CMakeLists.txt", "tools/tool.cpp", "vcpkg.json"}));
    const auto& top = change_of(changes, "CMakeLists.txt").new_text;
    EXPECT_TRUE(top.contains("find_package(fmt CONFIG REQUIRED)\n"));
    EXPECT_TRUE(top.ends_with("add_subdirectory(app)\n\nadd_subdirectory(tools)\n"));
    EXPECT_EQ(change_of(changes, "app/CMakeLists.txt").new_text, "add_executable(app)\n"
                                                                 "target_sources(app PRIVATE main.cpp)\n"
                                                                 "target_link_libraries(app\n"
                                                                 "    PRIVATE\n"
                                                                 "        core\n"
                                                                 "        fmt::fmt\n"
                                                                 ")\n");
    const auto& tools = change_of(changes, "tools/CMakeLists.txt");
    EXPECT_EQ(tools.old_text, std::nullopt);
    EXPECT_EQ(tools.new_text, "add_executable(tool)\ntarget_sources(tool PRIVATE tool.cpp)\n");
    EXPECT_EQ(change_of(changes, "tools/tool.cpp").new_text, "");
    EXPECT_TRUE(change_of(changes, "vcpkg.json").new_text.contains("\"fmt\""));
}

namespace {

const Files AliasFiles{
    {"CMakeLists.txt", "add_library(core STATIC)\n"
                       "add_library(Demo::core ALIAS core)\n"
                       "target_sources(core PRIVATE core.cpp)\n"
                       "\n"
                       "add_subdirectory(app)\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_link_libraries(app PRIVATE Demo::core)\n"
                           "add_library(Demo::legacy ALIAS core)\n"},
};

SettingValue alias(std::string name, DeclaringCall call = {}) {
    return {.value = std::move(name), .visibility = Visibility::None, .call = std::move(call)};
}

// The project of AliasFiles: `core` has the unlocked alias `Demo::core` and the alias `Demo::legacy` locked in
// `app/`, `app` links `Demo::core`.
Project alias_project() {
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
                .definition_line = 1, .editable = true};
    core.declared.sources = {written("core.cpp", Visibility::Private, "CMakeLists.txt", 3)};
    core.declared.aliases = {
        alias("Demo::core", {.file = "CMakeLists.txt", .line = 2}),
        alias("Demo::legacy", {.file = "app/CMakeLists.txt", .line = 3, .lock = CallLock::OtherFile})};
    Target app{.name = "app", .type = TargetType::Executable, .directory = 1, .dependencies = {"core"},
               .definition_file = "app/CMakeLists.txt", .definition_line = 1, .editable = true};
    app.declared.links = {written("Demo::core", Visibility::Private, "app/CMakeLists.txt", 2)};
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"core"}},
                    Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                   {core, app},
                   {{"Demo::core", "core"}, {"Demo::legacy", "core"}},
                   "Demo"};
}

// `pending` with the target `name` changed by `edit` and marked as changed.
template <class Edit>
PendingProject with_target(PendingProject pending, std::string_view name, Edit edit) {
    auto targets = pending.project.targets();
    edit(*std::ranges::find(targets, name, &Target::name));
    pending.project = Project{pending.project.directories(), std::move(targets), pending.project.aliases(),
                              pending.project.name()};
    pending.changed_targets.emplace(name);
    return pending;
}

std::vector<FileChange> alias_changes_of(const PendingProject& pending) {
    const auto changes = project_changes(alias_project(), pending, [](const std::string& path) {
        return AliasFiles.contains(path) ? std::optional{AliasFiles.at(path)} : std::nullopt;
    });
    EXPECT_TRUE(changes.has_value()) << changes.error();
    return changes.value_or(std::vector<FileChange>{});
}

PendingProject alias_pending() { return {.source_folder = NoFolder, .project = alias_project()}; }

}  // namespace

// A1: the alias Demo::core added to core is written right after add_library(core ...), in that file only.
TEST(ProjectWriter, NewAliasIsWrittenAfterTheAddCallOfItsTarget) {
    const auto pending = with_target(sample_pending(), "core",
                                     [](Target& core) { core.declared.aliases.push_back(alias("Demo::core")); });

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n"
                                   "find_package(Foo_Bar CONFIG REQUIRED)\n"
                                   "\n"
                                   "add_library(core STATIC)\n"
                                   "add_library(Demo::core ALIAS core)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "target_link_libraries(core PUBLIC Foo_Bar::Foo_Bar)\n"
                                   "\n"
                                   "add_subdirectory(app)\n");
}

TEST(ProjectWriter, NewAliasOfANewTargetIsWrittenAfterItsAddCall) {
    auto pending = edited(create_target(sample_pending(), {.name = "cli", .directory = 1}));
    pending = with_target(pending, "cli", [](Target& cli) { cli.declared.aliases.push_back(alias("Demo::cli")); });

    const auto changes = changes_of(pending);

    EXPECT_EQ(change_of(changes, "app/CMakeLists.txt").new_text,
              SampleFiles.at("app/CMakeLists.txt") +
                  "\nadd_executable(cli)\nadd_executable(Demo::cli ALIAS cli)\ntarget_sources(cli PRIVATE cli.cpp)\n");
}

TEST(ProjectWriter, RenamedAliasIsRenamedInTheFile) {
    const auto pending =
        with_target(alias_pending(), "core", [](Target& core) { core.declared.aliases[0].value = "Demo::base"; });

    const auto changes = alias_changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_library(core STATIC)\n"
                                   "add_library(Demo::base ALIAS core)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "\n"
                                   "add_subdirectory(app)\n");
}

TEST(ProjectWriter, RemovedAliasIsRemovedFromTheFile) {
    const auto pending = with_target(alias_pending(), "core", [](Target& core) {
        core.declared.aliases.erase(core.declared.aliases.begin());
    });

    const auto changes = alias_changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_library(core STATIC)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "\n"
                                   "add_subdirectory(app)\n");
}

TEST(ProjectWriter, TargetWhoseLinkChangedToAnAliasIsRewritten) {
    auto pending = with_target(sample_pending(), "core",
                               [](Target& core) { core.declared.aliases.push_back(alias("Demo::core")); });
    pending = with_target(pending, "app", [](Target& app) { app.declared.links[0].value = "Demo::core"; });

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt"}));
    EXPECT_EQ(change_of(changes, "app/CMakeLists.txt").new_text, "add_executable(app)\n"
                                                                 "target_sources(app PRIVATE main.cpp)\n"
                                                                 "target_link_libraries(app PRIVATE Demo::core)\n");
    EXPECT_TRUE(change_of(changes, "CMakeLists.txt").new_text.contains("add_library(Demo::core ALIAS core)\n"));
}

TEST(ProjectWriter, LockedAliasInAnotherFileIsKeptAndItsFileDoesNotChange) {
    const auto pending = with_target(alias_pending(), "core",
                                     [](Target& core) { core.declared.aliases.push_back(alias("Demo::extra")); });

    const auto changes = alias_changes_of(pending);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_library(core STATIC)\n"
                                   "add_library(Demo::core ALIAS core)\n"
                                   "add_library(Demo::extra ALIAS core)\n"
                                   "target_sources(core PRIVATE core.cpp)\n"
                                   "\n"
                                   "add_subdirectory(app)\n");
}

TEST(ProjectWriter, TargetWithAliasesRewrittenWithNoChangeGivesNoChange) {
    const auto pending = with_target(alias_pending(), "core", [](Target&) {});

    EXPECT_EQ(alias_changes_of(pending), std::vector<FileChange>{});
}

TEST(ProjectWriter, AliasOfASecondTargetOfOneFileKeepsTheLinesOfTheFirst) {
    const Files files{{"CMakeLists.txt", "add_library(a STATIC)\n"
                                         "add_library(A::a ALIAS a)\n"
                                         "add_library(b STATIC)\n"
                                         "target_sources(a PRIVATE a.cpp)\n"}};
    Target a{.name = "a", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
             .definition_line = 1, .editable = true};
    a.declared.sources = {written("a.cpp", Visibility::Private, "CMakeLists.txt", 4)};
    a.declared.aliases = {alias("A::a", {.file = "CMakeLists.txt", .line = 2})};
    Target b{.name = "b", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt",
             .definition_line = 3, .editable = true};
    const Project loaded{{Directory{.source_path = ".", .targets = {"a", "b"}}}, {a, b}, {{"A::a", "a"}}};
    auto pending = with_target({.source_folder = NoFolder, .project = loaded}, "a",
                               [](Target& target) { target.declared.aliases[0].value = "A::first"; });
    pending = with_target(pending, "b", [](Target& target) { target.declared.aliases.push_back(alias("A::b")); });

    const auto changes = project_changes(loaded, pending, [&](const std::string& path) {
        return files.contains(path) ? std::optional{files.at(path)} : std::nullopt;
    });

    ASSERT_TRUE(changes.has_value()) << changes.error();
    ASSERT_EQ(paths(*changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes->front().new_text, "add_library(a STATIC)\n"
                                         "add_library(A::first ALIAS a)\n"
                                         "target_sources(a PRIVATE a.cpp)\n"
                                         "add_library(b STATIC)\n"
                                         "add_library(A::b ALIAS b)\n");
}

namespace {

// `src/CMakeLists.txt` of the real test T3: `core` is created by `add_library(core)`, with no type keyword.
const Files UntypedFiles{{"src/CMakeLists.txt", "add_library(core)\n"
                                                "target_sources(core PRIVATE a.cpp)\n"
                                                "add_library(Old::core ALIAS core)\n"}};

Project untyped_project() {
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "src/CMakeLists.txt",
                .definition_line = 1, .editable = true};
    core.declared.sources = {written("a.cpp", Visibility::Private, "src/CMakeLists.txt", 2)};
    core.declared.aliases = {alias("Old::core", {.file = "src/CMakeLists.txt", .line = 3})};
    return Project{{Directory{.source_path = "src", .targets = {"core"}}}, {core}, {{"Old::core", "core"}}, "Demo"};
}

std::string untyped_text_of(const PendingProject& pending) {
    const auto changes = project_changes(untyped_project(), pending, [](const std::string& path) {
        return UntypedFiles.contains(path) ? std::optional{UntypedFiles.at(path)} : std::nullopt;
    });
    EXPECT_TRUE(changes.has_value()) << changes.error();
    return changes && changes->size() == 1 ? changes->front().new_text : std::string{};
}

PendingProject untyped_pending() { return {.source_folder = NoFolder, .project = untyped_project()}; }

}  // namespace

// T3 A1: an add call written with no type keyword keeps none when its target is rewritten.
TEST(ProjectWriter, AddCallWithoutTypeKeywordKeepsNoneWhenAnAliasIsRenamed) {
    const auto pending =
        with_target(untyped_pending(), "core", [](Target& core) { core.declared.aliases[0].value = "Demo::core"; });

    EXPECT_EQ(untyped_text_of(pending), "add_library(core)\n"
                                        "add_library(Demo::core ALIAS core)\n"
                                        "target_sources(core PRIVATE a.cpp)\n");
}

TEST(ProjectWriter, AddCallWithoutTypeKeywordKeepsNoneWhenItsTargetIsRenamed) {
    const auto pending = edited(rename_target(untyped_pending(), "core", "base"));

    EXPECT_TRUE(untyped_text_of(pending).starts_with("add_library(base)\n"));
}

TEST(ProjectWriter, AddCallWithoutTypeKeywordGetsTheKeywordOfAChangedType) {
    const auto pending = edited(change_type(untyped_pending(), "core", TargetType::SharedLibrary));

    EXPECT_TRUE(untyped_text_of(pending).starts_with("add_library(core SHARED)\n"));
}
