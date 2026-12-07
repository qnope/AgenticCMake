#include <gtest/gtest.h>

#include <array>
#include <optional>
#include <vector>

#include "cmake/cmake_messages.h"
#include "model/cmake_problems_model.h"

#include "gui/palette.h"
#include "gui/problem_colors.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using cmake::CMakeMessage;
using cmake::CMakeSeverity;

namespace {

constexpr std::array Severities{CMakeSeverity::Error, CMakeSeverity::Warning, CMakeSeverity::Deprecation};

}  // namespace

TEST(SeverityColor, DiffersForEachSeverityInEachTheme) {
    for (const auto& palette : built_in_palettes()) {
        const Color error = severity_color(palette, CMakeSeverity::Error);
        const Color warning = severity_color(palette, CMakeSeverity::Warning);
        const Color deprecation = severity_color(palette, CMakeSeverity::Deprecation);
        EXPECT_NE(error, warning) << palette.id;
        EXPECT_NE(error, deprecation) << palette.id;
        EXPECT_NE(warning, deprecation) << palette.id;
    }
}

TEST(SeverityColor, IsReadableOnTheBackgroundOfEachTheme) {
    for (const auto& palette : built_in_palettes()) {
        for (const auto severity : Severities) {
            EXPECT_GE(contrast_ratio(severity_color(palette, severity), palette.base), 4.5) << palette.id;
            EXPECT_GE(contrast_ratio(severity_color(palette, severity), palette.window), 4.5) << palette.id;
        }
    }
}

TEST(SeverityColor, ErrorIsRedWarningOrangeDeprecationYellowBrown) {
    for (const auto& palette : built_in_palettes()) {
        const Color error = severity_color(palette, CMakeSeverity::Error);
        const Color warning = severity_color(palette, CMakeSeverity::Warning);
        const Color deprecation = severity_color(palette, CMakeSeverity::Deprecation);
        // Red, then orange, then yellow-brown: more green for the same red, and always less blue than red.
        EXPECT_GT(error.red, 2 * error.green) << palette.id;
        EXPECT_GT(warning.green * error.red, error.green * warning.red) << palette.id;
        EXPECT_GT(deprecation.green * warning.red, warning.green * deprecation.red) << palette.id;
        for (const Color color : {error, warning, deprecation}) {
            EXPECT_GT(color.red, color.blue) << palette.id;
        }
    }
}

TEST(ProblemCellColor, SeverityAndMessageCellsTakeTheColorOfTheirRowSeverity) {
    const model::CMakeProblemsModel problems({
        CMakeMessage{.severity = CMakeSeverity::Warning, .file = "CMakeLists.txt", .line = 3, .text = "w"},
        CMakeMessage{.severity = CMakeSeverity::Error, .file = std::nullopt, .line = std::nullopt, .text = "e"},
    });
    const Palette light = palette_by_id("light");
    EXPECT_EQ(problem_cell_color(light, problems.index(0, 0)), severity_color(light, CMakeSeverity::Warning));
    EXPECT_EQ(problem_cell_color(light, problems.index(0, 3)), severity_color(light, CMakeSeverity::Warning));
    EXPECT_EQ(problem_cell_color(light, problems.index(1, 0)), severity_color(light, CMakeSeverity::Error));
    EXPECT_EQ(problem_cell_color(light, problems.index(1, 3)), severity_color(light, CMakeSeverity::Error));
}

TEST(ProblemCellColor, FileAndLineCellsKeepTheNormalColor) {
    const model::CMakeProblemsModel problems({
        CMakeMessage{.severity = CMakeSeverity::Error, .file = "CMakeLists.txt", .line = 3, .text = "e"},
    });
    const Palette dark = palette_by_id("dark");
    EXPECT_EQ(problem_cell_color(dark, problems.index(0, 1)), std::nullopt);
    EXPECT_EQ(problem_cell_color(dark, problems.index(0, 2)), std::nullopt);
}

TEST(LogLineSeverities, LinesOfAMessageBlockGetItsSeverityTheOtherLinesNone) {
    const auto severities = log_line_severities(
        "/usr/bin/cmake -S /src -B /build\n"
        "-- The CXX compiler identification is GNU 14.2.0\n"
        "CMake Error at src/CMakeLists.txt:12 (add_executable):\n"
        "  Cannot find source file:\n"
        "\n"
        "    main.cpp\n"
        "Call Stack (most recent call first):\n"
        "  CMakeLists.txt:4 (add_subdirectory)\n"
        "-- Configuring incomplete, errors occurred!\n");
    using enum CMakeSeverity;
    const std::vector<std::optional<CMakeSeverity>> expected{
        std::nullopt, std::nullopt, Error, Error, Error, Error, Error, Error, std::nullopt};
    EXPECT_EQ(severities, expected);
}

TEST(LogLineSeverities, WarningAndDeprecationBlocksGetTheirSeverity) {
    const auto severities = log_line_severities(
        "CMake Warning (dev) at CMakeLists.txt:3 (project):\n"
        "  dev warning\n"
        "CMake Deprecation Warning at CMakeLists.txt:1 (cmake_minimum_required):\n"
        "  old\n"
        "-- Done\n");
    using enum CMakeSeverity;
    const std::vector<std::optional<CMakeSeverity>> expected{Warning, Warning, Deprecation, Deprecation,
                                                             std::nullopt};
    EXPECT_EQ(severities, expected);
}

TEST(LogLineSeverities, DeprecatedAuthorAndDevErrorBlocksOfCMake45GetTheirSeverity) {
    const auto severities = log_line_severities(
        "CMake Warning (deprecated) at CMakeLists.txt:1 (cmake_minimum_required):\n"
        "  old\n"
        "CMake Warning (author) at CMakeLists.txt:4 (message):\n"
        "  author\n"
        "CMake Error (dev) at CMakeLists.txt:6 (project):\n"
        "  dev error\n"
        "-- Done\n");
    using enum CMakeSeverity;
    const std::vector<std::optional<CMakeSeverity>> expected{Deprecation, Deprecation, Warning, Warning,
                                                             Error,       Error,       std::nullopt};
    EXPECT_EQ(severities, expected);
}

TEST(LogLineSeverities, MessageWithoutLocationIsColoredOnItsLine) {
    const auto severities = log_line_severities("CMake Error: The source directory \"/x\" does not exist.\nok\n");
    const std::vector<std::optional<CMakeSeverity>> expected{CMakeSeverity::Error, std::nullopt};
    EXPECT_EQ(severities, expected);
}
