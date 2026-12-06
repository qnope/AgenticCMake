#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/read_tool_calls.h"
#include "cmake/block_condition.h"
#include "cmake/cmake_cache.h"
#include "model/project.h"
#include "tool/preset_commands.h"
#include "tool/project_tools.h"

// The project, the folders on disk, the presets and the cache that the tests of the read tools read.

namespace agentic_cmake::read_tools_fixture {

inline const cmake::BlockCondition UseApp{.option = cmake::OptionTerm{.name = "USE_APP"}};
inline const cmake::BlockCondition OnWindows{.platform = cmake::PlatformTerm{.platforms = {cmake::Platform::Windows}}};
inline const cmake::ConfigurationTerm InDebug{.configurations = {cmake::Configuration::Debug}};

// The project `demo`: the folders `.`, `libs`, `libs/core` (target `core`) and `app` (target `app`, added under
// the option USE_APP). `core` defines CORE, and WIN_ONLY in Debug in the `if(WIN32)` branch of its chain
// `if(WIN32) else()`.
model::Project demo_project();
// The folders on disk of demo_project().
tool::FolderReaderFactory demo_folders();
// CMakePresets.json (configure and build preset `debug`) and CMakeUserPresets.json (configure preset `mine`).
tool::PresetsStorage memory_presets(const std::filesystem::path& file);
// The entries CMAKE_BUILD_TYPE (Debug) and OPT (OFF).
std::vector<cmake::CacheEntry> cache_entries();

// The read tools of read_ai_tools(), called on the project tools of demo_project(), loaded or not.
class ReadToolCallsTest : public ::testing::Test {
protected:
    void load() {
        tools.loaded({.project = demo_project(), .source_folder = "/demo", .cache_entries = cache_entries()});
    }

    ai::ToolResult call(std::string_view name, std::string_view arguments = "{}") {
        static const auto all = ai::read_ai_tools();
        const auto found = std::ranges::find(all, name, [](const ai::AiTool& tool) { return tool.definition.name; });
        if (found == all.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments);
    }

    // The JSON text of a tool that is not refused.
    std::string text(std::string_view name, std::string_view arguments = "{}") {
        const auto result = call(name, arguments);
        EXPECT_TRUE(result.has_value()) << result.error_or("");
        return result.value_or("");
    }

    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}, memory_presets, demo_folders()};
};

}  // namespace agentic_cmake::read_tools_fixture
