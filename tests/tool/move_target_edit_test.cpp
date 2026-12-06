#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "model/disk_moves.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/empty_folder.h"
#include "tool/move_target_edit.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

constexpr auto CoreFile = "libs/core/CMakeLists.txt";

// The CMakeLists.txt of libs/core: a comment, then the calls of `core`.
constexpr auto CoreCMakeLists = "# The core library\n"
                                "add_library(core STATIC)\n"
                                "add_library(Lib::core ALIAS core)\n"
                                "target_sources(core PRIVATE src/core.cpp core.h ../shared/x.cpp)\n"
                                "target_include_directories(core PUBLIC include)\n"
                                "target_compile_definitions(core PRIVATE CORE=1)\n";

SettingValue value(std::string text, int line, Visibility visibility = Visibility::Private) {
    return {.value = std::move(text), .visibility = visibility, .call = {.file = CoreFile, .line = line}};
}

Target core_target() {
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .directory = 2,
                .definition_file = CoreFile,
                .definition_line = 2,
                .editable = true};
    core.declared.aliases = {value("Lib::core", 3, Visibility::None)};
    core.declared.sources = {value("src/core.cpp", 4), value("core.h", 4), value("../shared/x.cpp", 4)};
    core.declared.include_directories = {value("include", 5, Visibility::Public)};
    core.declared.compile_definitions = {value("CORE=1", 6)};
    return core;
}

// The folders `.`, `libs`, `libs/core` (target `core`) and `app` (target `app`, which links `core`).
PendingProject core_project() {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 3}},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
        Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
        Directory{.source_path = "app", .parent = 0, .targets = {"app"}},
    };
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 3,
               .dependencies = {"core"},
               .definition_file = "app/CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.sources = {value("main.cpp", 2)};
    app.declared.links = {value("core", 3)};
    return PendingProject{.source_folder = "/project",
                          .project = Project{std::move(directories), {core_target(), app}, {{"Lib::core", "core"}}}};
}

// The pending project after `edit` changed its directories and targets.
PendingProject edited(const PendingProject& pending,
                      const std::function<void(std::vector<Directory>&, std::vector<Target>&)>& edit) {
    auto directories = pending.project.directories();
    auto targets = pending.project.targets();
    edit(directories, targets);
    auto result = pending;
    result.project = Project{std::move(directories), std::move(targets), pending.project.aliases()};
    return result;
}

// The project with the new folder `path` under the folder at `parent`.
PendingProject with_folder(const PendingProject& pending, const std::string& path, std::size_t parent) {
    return edited(pending, [&](auto& directories, auto&) {
        directories[parent].subdirectories.push_back(directories.size());
        directories.push_back(Directory{.source_path = path, .parent = parent});
    });
}

// The project with `target` added to the folder at its directory index.
PendingProject with_target(const PendingProject& pending, Target target) {
    return edited(pending, [&](auto& directories, auto& targets) {
        directories[target.directory].targets.push_back(target.name);
        targets.push_back(std::move(target));
    });
}

// The project where `change` changed the target `core`.
PendingProject with_core(const PendingProject& pending, const std::function<void(Target&)>& change) {
    return edited(pending, [&](auto&, auto& targets) {
        change(*std::ranges::find(targets, std::string{"core"}, &Target::name));
    });
}

// The project where libs/core also holds the library `extra`, so that it stays when `core` leaves it.
PendingProject with_extra_target() {
    return with_target(core_project(),
                       Target{.name = "extra", .type = TargetType::StaticLibrary, .directory = 2, .editable = true});
}

using Disk = std::map<std::string, FolderContent>;

// The disk of the project: libs/core holds its CMakeLists.txt, core.h, src/core.cpp and include/api.h.
Disk core_disk() {
    return Disk{
        {"libs/core", FolderContent{.entries = {"CMakeLists.txt", "core.h", "include", "src"},
                                    .cmake_lists = CoreCMakeLists}},
        {"libs/core/src", FolderContent{.entries = {"core.cpp"}}},
        {"libs/core/include", FolderContent{.entries = {"api.h"}}},
        {"app", FolderContent{.entries = {"CMakeLists.txt", "main.cpp"}, .cmake_lists = "add_executable(app)\n"}},
    };
}

FolderReader reading(Disk disk) {
    return [disk = std::move(disk)](const std::string& folder) {
        const auto found = disk.find(folder);
        return found == disk.end() ? FolderContent{} : found->second;
    };
}

EditResult move_core(const PendingProject& pending, std::string_view folder, Disk disk = core_disk()) {
    return move_target(pending, "core", folder, reading(std::move(disk)));
}

const Target& core_of(const EditResult& result) {
    return *std::ranges::find(result->project.targets(), std::string{"core"}, &Target::name);
}

std::string folder_of(const EditResult& result, const Target& target) {
    return result->project.directories()[target.directory].source_path;
}

std::vector<std::string> values_of(const std::vector<SettingValue>& values) {
    std::vector<std::string> texts;
    std::ranges::transform(values, std::back_inserter(texts), &SettingValue::value);
    return texts;
}

bool has_folder(const EditResult& result, std::string_view path) {
    return std::ranges::contains(result->project.directories(), path, &Directory::source_path);
}

bool moves_from(const EditResult& result, std::string_view from) {
    return std::ranges::contains(result->disk_moves, from, &DiskMove::from);
}

}  // namespace

TEST(MoveTargetEdit, TheTargetIsInTheNewFolderMarkedChangedWithItsOtherValuesKept) {
    const auto result = move_core(core_project(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& core = core_of(result);
    EXPECT_EQ(folder_of(result, core), "app");
    const auto app_folder =
        std::ranges::find(result->project.directories(), std::string{"app"}, &Directory::source_path);
    EXPECT_TRUE(std::ranges::contains(app_folder->targets, std::string{"core"}));
    EXPECT_TRUE(result->changed_targets.contains("core"));
    EXPECT_EQ(values_of(core.declared.aliases), (std::vector<std::string>{"Lib::core"}));
    EXPECT_EQ(result->project.aliases().at("Lib::core"), "core");
    EXPECT_EQ(values_of(core.declared.compile_definitions), (std::vector<std::string>{"CORE=1"}));
}

TEST(MoveTargetEdit, TheListedFilesOfTheOldFolderMoveWithTheirLayout) {
    const auto result = move_core(core_project(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& moves = result->disk_moves;
    EXPECT_TRUE(std::ranges::contains(moves, DiskMove{MoveKind::File, "libs/core/src/core.cpp", "app/src/core.cpp"}));
    EXPECT_TRUE(std::ranges::contains(moves, DiskMove{MoveKind::File, "libs/core/core.h", "app/core.h"}));
}

TEST(MoveTargetEdit, ThePathValuesAreRewrittenFromTheNewFolder) {
    const auto result = move_core(core_project(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& core = core_of(result);
    EXPECT_EQ(values_of(core.declared.sources),
              (std::vector<std::string>{"src/core.cpp", "core.h", "../libs/shared/x.cpp"}));
    EXPECT_EQ(values_of(core.declared.include_directories), (std::vector<std::string>{"include"}));
    EXPECT_TRUE(std::ranges::contains(result->disk_moves,
                                      DiskMove{MoveKind::Folder, "libs/core/include", "app/include"}));
}

TEST(MoveTargetEdit, ASourceListedByAnotherTargetDoesNotMoveAndIsRewritten) {
    Target other{.name = "other", .type = TargetType::Executable, .directory = 0, .editable = true};
    other.declared.sources = {value("libs/core/core.h", 1)};

    const auto result = move_core(with_target(core_project(), other), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(moves_from(result, "libs/core/core.h"));
    EXPECT_EQ(values_of(core_of(result).declared.sources)[1], "../libs/core/core.h");
}

TEST(MoveTargetEdit, ASourceInAProjectSubfolderDoesNotMoveAndIsRewritten) {
    auto pending = with_folder(core_project(), "libs/core/tests", 2);
    pending = with_core(pending, [](Target& core) { core.declared.sources.push_back(value("tests/t.cpp", 4)); });

    const auto result = move_core(pending, "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(moves_from(result, "libs/core/tests/t.cpp"));
    EXPECT_EQ(values_of(core_of(result).declared.sources).back(), "../libs/core/tests/t.cpp");
}

TEST(MoveTargetEdit, AnOutsideSourceIsRewrittenFromADeeperFolder) {
    const auto result = move_core(with_folder(core_project(), "app/bar", 3), "app/bar");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(values_of(core_of(result).declared.sources)[2], "../../libs/shared/x.cpp");
}

TEST(MoveTargetEdit, TheOldFolderLeftWithACommentCMakeListsIsRemoved) {
    const auto result = move_core(core_project(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(has_folder(result, "libs/core"));
    const auto libs = std::ranges::find(result->project.directories(), std::string{"libs"}, &Directory::source_path);
    EXPECT_TRUE(libs->subdirectories.empty());
    EXPECT_EQ(folder_of(result, core_of(result)), "app");
}

TEST(MoveTargetEdit, TheOldFolderHoldingAnotherTargetStays) {

    const auto result = move_core(with_extra_target(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(has_folder(result, "libs/core"));
    EXPECT_EQ(folder_of(result, core_of(result)), "app");
}

TEST(MoveTargetEdit, AMoveThereAndBackLeavesNoDiskMove) {
    const auto there = move_core(with_extra_target(), "app");
    ASSERT_TRUE(there.has_value()) << there.error();

    const auto back = move_core(*there, "libs/core");

    ASSERT_TRUE(back.has_value()) << back.error();
    EXPECT_TRUE(back->disk_moves.empty());
    EXPECT_EQ(folder_of(back, core_of(back)), "libs/core");
    EXPECT_EQ(values_of(core_of(back).declared.sources),
              (std::vector<std::string>{"src/core.cpp", "core.h", "../shared/x.cpp"}));
    EXPECT_EQ(values_of(core_of(back).declared.include_directories), (std::vector<std::string>{"include"}));
}

TEST(MoveTargetEdit, AFilePendingMovedToTheNewPlaceIsRefused) {
    auto pending = with_extra_target();
    pending.disk_moves = {DiskMove{MoveKind::File, "tools/core.cpp", "app/src/core.cpp"}};

    const auto result = move_core(pending, "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("app/src/core.cpp")) << result.error();
}

TEST(MoveTargetEdit, AFileLandingInAPendingMovedFolderThatHoldsItIsRefused) {
    Target other{.name = "other",
                 .type = TargetType::StaticLibrary,
                 .directory = 4,
                 .definition_file = "libs/other/CMakeLists.txt",
                 .editable = true};
    other.declared.sources = {value("include/api.h", 2)};
    auto disk = core_disk();
    disk["libs/other"] = FolderContent{.entries = {"CMakeLists.txt", "include"}};
    disk["libs/other/include"] = FolderContent{.entries = {"api.h"}};
    const auto there = move_core(with_target(with_folder(core_project(), "libs/other", 1), other), "app", disk);
    ASSERT_TRUE(there.has_value()) << there.error();
    ASSERT_TRUE(std::ranges::contains(there->disk_moves,
                                      DiskMove{MoveKind::Folder, "libs/core/include", "app/include"}));

    const auto result = move_target(*there, "other", "app", reading(disk));

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("app/include/api.h")) << result.error();
}

TEST(MoveTargetEdit, AMoveToItsOwnFolderChangesNothing) {
    const auto pending = core_project();

    const auto result = move_core(pending, "libs/core");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(*result, pending);
}

TEST(MoveTargetEdit, AnExternalTargetIsRefused) {
    const auto result = move_core(with_core(core_project(), [](Target& core) { core.external = true; }), "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("core")) << result.error();
}

TEST(MoveTargetEdit, AConditionalTargetIsRefused) {
    const auto result = move_core(with_core(core_project(), [](Target& core) { core.conditional = true; }), "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("core")) << result.error();
}

TEST(MoveTargetEdit, ANotEditableTargetIsRefused) {
    const auto result = move_core(with_core(core_project(), [](Target& core) { core.editable = false; }), "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("core")) << result.error();
}

TEST(MoveTargetEdit, ATargetWithALockedCallIsRefused) {
    const auto pending = with_core(core_project(), [](Target& core) {
        core.declared.compile_definitions[0].call.lock = CallLock::Block;
    });

    const auto result = move_core(pending, "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("core")) << result.error();
}

TEST(MoveTargetEdit, AFileThatExistsOnDiskAtTheNewPlaceIsRefused) {
    auto disk = core_disk();
    disk["app"].entries.push_back("src");
    disk["app/src"] = FolderContent{.entries = {"core.cpp"}};

    const auto result = move_core(core_project(), "app", disk);

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("app/src/core.cpp")) << result.error();
}

TEST(MoveTargetEdit, AFileListedInTheProjectAtTheNewPlaceIsRefused) {
    const auto pending = edited(core_project(), [](auto&, auto& targets) {
        auto& app = *std::ranges::find(targets, std::string{"app"}, &Target::name);
        app.declared.sources.push_back(value("src/core.cpp", 2));
    });

    const auto result = move_core(pending, "app");

    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains("app/src/core.cpp")) << result.error();
}
