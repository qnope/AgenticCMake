#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/move_tool_calls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/empty_folder.h"
#include "tool/preset_commands.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using model::Directory;
using model::PendingProject;
using model::Project;
using model::Target;
using model::TargetType;
using model::Visibility;

namespace {

Target library(std::string name, std::size_t directory, const std::string& folder, std::string source) {
    const auto file = folder + "/CMakeLists.txt";
    Target result{.name = std::move(name),
                  .type = TargetType::StaticLibrary,
                  .directory = directory,
                  .definition_file = file,
                  .definition_line = 1,
                  .editable = true};
    result.declared.sources = {
        {.value = std::move(source), .visibility = Visibility::Private, .call = {.file = file, .line = 2}}};
    return result;
}

// The folders `.`, `libs`, `libs/core` (target `core`) and `app` (target `app`).
Project move_project() {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 3}},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
        Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
        Directory{.source_path = "app", .parent = 0, .targets = {"app"}},
    };
    auto app = library("app", 3, "app", "main.cpp");
    app.type = TargetType::Executable;
    return Project{std::move(directories), {library("core", 2, "libs/core", "core.cpp"), app}};
}

using Disk = std::map<std::string, tool::FolderContent>;

// The folders on disk of move_project(); `app` also holds `app_files`.
Disk move_disk(std::vector<std::string> app_files = {}) {
    app_files.insert(app_files.begin(), {"CMakeLists.txt", "main.cpp"});
    return Disk{
        {".", {.entries = {"CMakeLists.txt", "libs", "app"},
               .cmake_lists = "add_subdirectory(libs)\nadd_subdirectory(app)\n"}},
        {"libs", {.entries = {"CMakeLists.txt", "core"}, .cmake_lists = "add_subdirectory(core)\n"}},
        {"libs/core", {.entries = {"CMakeLists.txt", "core.cpp"},
                       .cmake_lists = "add_library(core STATIC)\ntarget_sources(core PRIVATE core.cpp)\n"}},
        {"app", {.entries = std::move(app_files),
                 .cmake_lists = "add_executable(app)\ntarget_sources(app PRIVATE main.cpp)\n"}},
    };
}

tool::FolderReaderFactory memory_folders(Disk disk) {
    return [disk = std::move(disk)](const std::filesystem::path&) -> tool::FolderReader {
        return [disk](const std::string& folder) {
            const auto found = disk.find(folder);
            return found == disk.end() ? tool::FolderContent{} : found->second;
        };
    };
}

tool::PresetsStorage no_presets(const std::filesystem::path&) {
    return {.read = []() -> std::expected<tool::PresetsText, std::string> { return tool::PresetsText{}; },
            .write = [](const tool::PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

// The project tools on move_project(), whose folders on disk are `disk`.
struct LoadedTools {
    explicit LoadedTools(Disk disk = move_disk()) : tools{tool::ProjectToolsCallbacks{}, no_presets,
                                                          memory_folders(std::move(disk))} {
        tools.loaded({.project = move_project(), .source_folder = "/demo"});
    }

    [[nodiscard]] PendingProject pending() const { return tools.project().value(); }

    tool::ProjectTools tools;
};

const ai::AiTool& tool_named(const std::vector<ai::AiTool>& tools, std::string_view name) {
    return *std::ranges::find(tools, name, [](const ai::AiTool& tool) { return tool.definition.name; });
}

ai::ToolResult call(LoadedTools& loaded, std::string_view name, std::string_view arguments) {
    const auto tools = ai::move_ai_tools();
    return ai::call_tool(tool_named(tools, name), loaded.tools, arguments);
}

std::string folder_of(const PendingProject& pending, std::string_view target) {
    const auto& targets = pending.project.targets();
    const auto& found = *std::ranges::find(targets, target, &Target::name);
    return pending.project.directories()[found.directory].source_path;
}

bool has_folder(const PendingProject& pending, std::string_view folder) {
    return std::ranges::contains(pending.project.directories(), folder, &Directory::source_path);
}

}  // namespace

TEST(MoveToolCallsTest, MoveTargetPutsTheTargetInTheFolderAsTheProjectToolsDo) {
    LoadedTools by_ai;
    LoadedTools by_hand;
    ASSERT_TRUE(by_hand.tools.move_target("core", "app").has_value());

    EXPECT_EQ(call(by_ai, "move_target", R"({"target":"core","folder":"app"})"), "OK");

    EXPECT_EQ(folder_of(by_ai.pending(), "core"), "app");
    EXPECT_FALSE(by_ai.pending().disk_moves.empty());
    EXPECT_EQ(by_ai.pending(), by_hand.pending());
}

TEST(MoveToolCallsTest, MoveFolderPutsTheFolderUnderTheNewParentAsTheProjectToolsDo) {
    LoadedTools by_ai;
    LoadedTools by_hand;
    ASSERT_TRUE(by_hand.tools.move_folder("libs/core", "app").has_value());

    EXPECT_EQ(call(by_ai, "move_folder", R"({"folder":"libs/core","new_parent":"app"})"), "OK");

    EXPECT_TRUE(has_folder(by_ai.pending(), "app/core"));
    EXPECT_FALSE(has_folder(by_ai.pending(), "libs/core"));
    EXPECT_EQ(by_ai.pending(), by_hand.pending());
}

TEST(MoveToolCallsTest, AMoveRefusedByTheProjectToolsGivesItsMessageAndChangesNothing) {
    LoadedTools by_ai{move_disk({"core.cpp"})};
    LoadedTools by_hand{move_disk({"core.cpp"})};
    const auto before = by_ai.pending();
    const auto refused = by_hand.tools.move_target("core", "app");
    ASSERT_FALSE(refused.has_value());

    EXPECT_EQ(call(by_ai, "move_target", R"({"target":"core","folder":"app"})"), std::unexpected(refused.error()));

    EXPECT_EQ(by_ai.pending(), before);
}

TEST(MoveToolCallsTest, BothToolsRequireTheirArguments) {
    LoadedTools loaded;

    EXPECT_EQ(call(loaded, "move_target", R"({"target":"core"})"), std::unexpected("Missing argument folder"));
    EXPECT_EQ(call(loaded, "move_folder", R"({"folder":"libs/core"})"),
              std::unexpected("Missing argument new_parent"));
}
