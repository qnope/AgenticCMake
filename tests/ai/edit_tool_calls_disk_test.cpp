#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "../tool/project_tools_test_helpers.h"
#include "temp_folder.h"
#include "ai/ai_tool.h"
#include "ai/edit_tool_calls.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::tool::project_tools_test;

namespace {

namespace fs = std::filesystem;

// The folder of the test, named after it, emptied.
fs::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "edit_tool_calls_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

}  // namespace

// B53, A1
TEST(EditToolCallsDisk, ApplyWithPendingEditsCallsTheReconfigure) {
    const auto folder = test_folder();
    std::ofstream{folder / "CMakeLists.txt"} << SampleCMakeLists;
    std::ofstream{folder / "main.cpp"} << "int main() {}\n";
    std::ofstream{folder / "other.cpp"} << "\n";
    Calls calls;
    tool::ProjectTools tools{calls.callbacks()};
    tools.loaded({.project = sample_project(), .source_folder = folder, .cache_entries = sample_entries()});
    ASSERT_TRUE(tools.add_source("app", "other.cpp").has_value());
    const auto edit_tools = ai::edit_ai_tools();
    const auto apply = std::ranges::find(edit_tools, std::string{"apply"},
                                         [](const ai::AiTool& tool) { return tool.definition.name; });
    ASSERT_NE(apply, edit_tools.end());

    EXPECT_EQ(ai::call_tool(*apply, tools, "{}"), "OK");

    ASSERT_EQ(calls.reconfigures.size(), 1U);
    EXPECT_TRUE(calls.reconfigures[0].empty());
}
