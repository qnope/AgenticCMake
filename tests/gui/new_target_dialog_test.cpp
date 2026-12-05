#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "gui/new_target_dialog.h"
#include "model/project.h"
#include "model/project_edits.h"
#include "model/target_structure_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;

namespace {

// The index of the directory `app` in the sample project.
constexpr std::size_t AppDirectory = 1;

// The directories `.` and `app` (in a source folder that does not exist on disk), and the target `core`.
model::PendingProject sample_pending() {
    return model::PendingProject{
        .source_folder = "/nonexistent/agentic_cmake_new_target_dialog_test",
        .project = model::Project{{model::Directory{.source_path = ".", .subdirectories = {1}, .targets = {"core"}},
                                   model::Directory{.source_path = "app", .parent = 0}},
                                  {model::Target{.name = "core",
                                                 .type = model::TargetType::StaticLibrary,
                                                 .definition_file = "CMakeLists.txt",
                                                 .editable = true}}},
    };
}

NewTargetFields fields_in_selected_directory(std::string name, int type_index) {
    return {.name = std::move(name), .type_index = type_index};
}

NewTargetFields fields_in_new_subdirectory(std::string name, std::string subdirectory) {
    return {.name = std::move(name), .type_index = 0, .new_subdirectory = true, .subdirectory = std::move(subdirectory)};
}

}  // namespace

class NewTargetRequestType : public testing::TestWithParam<std::pair<int, model::TargetType>> {};

TEST_P(NewTargetRequestType, ChosenTypeIsTheTypeOfTheRequest) {
    const auto [index, type] = GetParam();
    EXPECT_EQ(new_target_request(fields_in_selected_directory("tool", index), AppDirectory).type, type);
}

INSTANTIATE_TEST_SUITE_P(SixTypes, NewTargetRequestType,
                         testing::Values(std::pair{0, model::TargetType::Executable},
                                         std::pair{1, model::TargetType::StaticLibrary},
                                         std::pair{2, model::TargetType::SharedLibrary},
                                         std::pair{3, model::TargetType::ModuleLibrary},
                                         std::pair{4, model::TargetType::ObjectLibrary},
                                         std::pair{5, model::TargetType::InterfaceLibrary}));

TEST(NewTargetRequest, SelectedDirectoryGivesARequestInThatDirectory) {
    const auto request = new_target_request(fields_in_selected_directory("tool", 0), AppDirectory);
    EXPECT_EQ(request.name, "tool");
    EXPECT_EQ(request.directory, AppDirectory);
    EXPECT_FALSE(request.subdirectory.has_value());
}

TEST(NewTargetRequest, SubdirectoryTypedButNotChosenIsIgnored) {
    auto fields = fields_in_new_subdirectory("tool", "tools");
    fields.new_subdirectory = false;
    EXPECT_FALSE(new_target_request(fields, AppDirectory).subdirectory.has_value());
}

TEST(NewTargetRequest, NewSubdirectoryGivesARequestInASubdirectoryOfTheSelectedDirectory) {
    const auto request = new_target_request(fields_in_new_subdirectory("tool", "tools"), AppDirectory);
    EXPECT_EQ(request.name, "tool");
    EXPECT_EQ(request.directory, AppDirectory);
    EXPECT_EQ(request.subdirectory, "tools");
}

TEST(NewTargetRequest, StaticLibraryInNewSubdirectoryToolsOfAppCreatesItInAppTools) {
    auto fields = fields_in_new_subdirectory("tool", "tools");
    fields.type_index = 1;
    const auto request = new_target_request(fields, AppDirectory);
    EXPECT_EQ(request.type, model::TargetType::StaticLibrary);
    const auto created = model::create_target(sample_pending(), request);
    ASSERT_TRUE(created.has_value()) << created.error();
    const auto& directories = created->project.directories();
    EXPECT_EQ(directories.back().source_path, "app/tools");
    EXPECT_EQ(directories.back().targets, std::vector<std::string>{"tool"});
}

TEST(NewTargetValidation, AcceptedRequestEnablesOkWithNoError) {
    const auto state = new_target_validation(
        sample_pending(), new_target_request(fields_in_new_subdirectory("tool", "tools"), AppDirectory));
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(NewTargetValidation, UsedNameDisablesOkAndShowsTheError) {
    const auto request = new_target_request(fields_in_selected_directory("core", 1), AppDirectory);
    const auto state = new_target_validation(sample_pending(), request);
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, model::create_target(sample_pending(), request).error());
    EXPECT_NE(state.error, "");
}

TEST(NewTargetValidation, EmptyNameDisablesOkAndShowsTheError) {
    const auto state =
        new_target_validation(sample_pending(), new_target_request(fields_in_selected_directory("", 0), AppDirectory));
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
}

TEST(NewTargetValidation, EmptySubdirectoryDisablesOkAndShowsTheError) {
    const auto request = new_target_request(fields_in_new_subdirectory("tool", ""), AppDirectory);
    const auto state = new_target_validation(sample_pending(), request);
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, model::create_target(sample_pending(), request).error());
}

TEST(NewTargetValidation, ExistingSubdirectoryDisablesOkAndShowsTheError) {
    const auto request = new_target_request(fields_in_new_subdirectory("tool", "app"), 0);
    const auto state = new_target_validation(sample_pending(), request);
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, model::create_target(sample_pending(), request).error());
}
