#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "temp_folder.h"
#include "tool/new_project.h"
#include "tool/preset_commands.h"
#include "tool/project_editing.h"
#include "tool/project_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::project_tools_test;
using agentic_cmake::presets::PresetKind;

namespace {

namespace fs = std::filesystem;

// The folder of the test, named after it, emptied.
fs::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "project_tools_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

std::string text_of(const fs::path& file) {
    std::ifstream stream{file};
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

struct ProjectToolsDisk : ::testing::Test {
    fs::path folder = test_folder();
    Calls calls;
    ProjectTools tools{calls.callbacks()};
};

// A1
TEST_F(ProjectToolsDisk, EditsOfEachKindAreUndoneInReverseOrderThenRedoneAndApplied) {
    std::ofstream{folder / "CMakeLists.txt"} << SampleCMakeLists;
    std::ofstream{folder / "main.cpp"} << "int main() {}\n";
    std::ofstream{folder / "CMakePresets.json"} << PresetsJson;
    tools.loaded({.project = sample_project(), .source_folder = folder, .cache_entries = sample_entries()});
    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(tools.add_preset(PresetKind::Configure, "ci").has_value());

    const std::vector<std::string> undone{"Add preset ci", "Set CMAKE_BUILD_TYPE", "New target"};
    for (const auto& text : undone) {
        EXPECT_EQ(tools.state().undo_text, text);
        ASSERT_TRUE(tools.undo().has_value());
    }
    EXPECT_EQ(text_of(folder / "CMakePresets.json"), PresetsJson);
    for (int redo = 0; redo < 3; ++redo) {
        ASSERT_TRUE(tools.redo().has_value());
    }
    ASSERT_TRUE(tools.apply().has_value());

    EXPECT_NE(text_of(folder / "CMakeLists.txt").find("add_library(util STATIC)"), std::string::npos);
    EXPECT_NE(text_of(folder / "CMakePresets.json").find("\"ci\""), std::string::npos);
    ASSERT_EQ(calls.reconfigures.size(), 1U);
    EXPECT_TRUE(calls.reconfigures[0].empty());
    EXPECT_EQ(tools.state().undo_text, "Apply");
}

// A2
TEST_F(ProjectToolsDisk, NewProjectIsAllowedWithNoProjectAndOnceLoadedReadOnlyEveryModifyingToolIsRefused) {
    const auto created = tools.new_project("demo", folder);

    ASSERT_EQ(created, folder / "demo");
    EXPECT_EQ(text_of(folder / "demo" / "CMakeLists.txt"), new_project_files("demo")[0].text);

    tools.loaded({.project = sample_project(), .source_folder = *created, .read_only = true});
    for (const auto& [tool, result] : run_every_modifying_tool(tools)) {
        EXPECT_FALSE(result.has_value()) << tool;
    }
    EXPECT_EQ(text_of(folder / "demo" / "CMakeLists.txt"), new_project_files("demo")[0].text);
}

// fix-change-type-duplicates-target: a target created and applied, then edited before the project is reloaded,
// is edited where it was written instead of being appended a second time.
TEST_F(ProjectToolsDisk, TypeOfATargetAppliedBeforeTheReloadIsChangedInPlace) {
    std::ofstream{folder / "CMakeLists.txt"} << SampleCMakeLists;
    std::ofstream{folder / "main.cpp"} << "int main() {}\n";
    tools.loaded({.project = sample_project(), .source_folder = folder});
    ASSERT_TRUE(tools.create_target({.name = "ui", .type = TargetType::SharedLibrary, .subdirectory = "ui"})
                    .has_value());
    ASSERT_TRUE(tools.apply().has_value());

    ASSERT_TRUE(tools.change_target_type("ui", TargetType::InterfaceLibrary).has_value());
    ASSERT_TRUE(tools.apply().has_value());

    EXPECT_EQ(text_of(folder / "ui" / "CMakeLists.txt"), "add_library(ui INTERFACE)\n");
}

TEST_F(ProjectToolsDisk, TargetAppliedBeforeTheReloadIsRenamedAndDeletedWhereItWasWritten) {
    std::ofstream{folder / "CMakeLists.txt"} << SampleCMakeLists;
    std::ofstream{folder / "main.cpp"} << "int main() {}\n";
    tools.loaded({.project = sample_project(), .source_folder = folder});
    ASSERT_TRUE(tools.create_target({.name = "ui", .type = TargetType::StaticLibrary}).has_value());
    ASSERT_TRUE(tools.apply().has_value());

    ASSERT_TRUE(tools.rename_target("ui", "widgets").has_value());
    ASSERT_TRUE(tools.apply().has_value());
    const auto renamed = text_of(folder / "CMakeLists.txt");
    ASSERT_TRUE(tools.delete_target("widgets").has_value());
    ASSERT_TRUE(tools.apply().has_value());

    EXPECT_EQ(renamed, SampleCMakeLists + "\nadd_library(widgets STATIC)\ntarget_sources(widgets PRIVATE ui.cpp)\n");
    EXPECT_EQ(text_of(folder / "CMakeLists.txt").find("widgets"), std::string::npos);
    EXPECT_EQ(text_of(folder / "CMakeLists.txt").find("(ui"), std::string::npos);
}

TEST_F(ProjectToolsDisk, NewProjectInAFolderThatIsNotEmptyIsRefusedWithTheMessageOfTheCheck) {
    std::ofstream{folder / "demo"} << "a file";
    const auto expected = check_new_project("demo", folder);

    EXPECT_EQ(tools.new_project("demo", folder), (std::unexpected{expected.error()}));
}

}  // namespace
