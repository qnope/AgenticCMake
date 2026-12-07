#include <gtest/gtest.h>

#include <optional>

#include "cmake/cmake_messages.h"
#include "model/cmake_problems_model.h"

#include "gui/configuration_panel.h"
#include "gui/read_only_open.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using cmake::CMakeMessage;
using cmake::CMakeSeverity;

TEST(ConfigurationButtons, EnabledForAnOpenEditableProjectThatIsNotLoading) {
    EXPECT_TRUE(configuration_buttons_enabled({.project_open = true, .read_only = false, .loading = false}));
}

TEST(ConfigurationButtons, DisabledWhileALoadRuns) {
    EXPECT_FALSE(configuration_buttons_enabled({.project_open = true, .read_only = false, .loading = true}));
}

TEST(ConfigurationButtons, DisabledForAReadOnlyProject) {
    EXPECT_FALSE(configuration_buttons_enabled({.project_open = true, .read_only = true, .loading = false}));
}

TEST(ConfigurationButtons, DisabledWithNoProject) {
    EXPECT_FALSE(configuration_buttons_enabled({.project_open = false, .read_only = false, .loading = false}));
}

TEST(ProblemLocation, RelativeFileIsUnderTheSourceFolderAtItsLine) {
    const model::CMakeProblemsModel problems(
        {CMakeMessage{.severity = CMakeSeverity::Error, .file = "src/CMakeLists.txt", .line = 12, .text = "e"}});
    EXPECT_EQ(problem_location(problems.index(0, 3), "/project"),
              (FileLocation{.file = "/project/src/CMakeLists.txt", .first_line = 12, .last_line = 12}));
}

TEST(ProblemLocation, AbsoluteFileIsKept) {
    const model::CMakeProblemsModel problems(
        {CMakeMessage{.severity = CMakeSeverity::Warning, .file = "/other/CMakeLists.txt", .line = 3, .text = "w"}});
    EXPECT_EQ(problem_location(problems.index(0, 0), "/project"),
              (FileLocation{.file = "/other/CMakeLists.txt", .first_line = 3, .last_line = 3}));
}

TEST(ProblemLocation, ProblemWithoutLocationGivesNone) {
    const model::CMakeProblemsModel problems({CMakeMessage{.severity = CMakeSeverity::Error, .file = std::nullopt, .line = std::nullopt, .text = "e"}});
    EXPECT_EQ(problem_location(problems.index(0, 0), "/project"), std::nullopt);
}

TEST(ProblemLocation, RowOfAFilteredModelGivesTheLocationOfItsMessage) {
    model::CMakeProblemsModel problems({
        CMakeMessage{.severity = CMakeSeverity::Warning, .file = "a.cmake", .line = 1, .text = "w"},
        CMakeMessage{.severity = CMakeSeverity::Error, .file = "b.cmake", .line = 2, .text = "e"},
    });
    problems.set_severity_shown(CMakeSeverity::Warning, false);
    EXPECT_EQ(problem_location(problems.index(0, 0), "/p"),
              (FileLocation{.file = "/p/b.cmake", .first_line = 2, .last_line = 2}));
}
