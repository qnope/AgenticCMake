#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_messages.h"

namespace {

using agentic_cmake::cmake::CMakeMessage;
using agentic_cmake::cmake::CMakeSeverity;
using agentic_cmake::cmake::message_location;
using agentic_cmake::cmake::parse_cmake_messages;

TEST(CMakeMessages, ErrorAtLocationReadsFileLineAndDedentedText) {
    const auto messages = parse_cmake_messages(
        "CMake Error at src/CMakeLists.txt:12 (add_executable):\n"
        "  Cannot find source file:\n"
        "\n"
        "    missing.cpp\n"
        "-- Configuring incomplete, errors occurred!\n");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0].severity, CMakeSeverity::Error);
    EXPECT_EQ(messages[0].file, std::optional<std::string>("src/CMakeLists.txt"));
    EXPECT_EQ(messages[0].line, std::optional<int>(12));
    EXPECT_EQ(messages[0].text, "Cannot find source file:\n\n  missing.cpp");
}

TEST(CMakeMessages, TwoIndentedLinesThenUnindentedLine) {
    const auto messages = parse_cmake_messages(
        "CMake Error at src/CMakeLists.txt:12 (add_executable):\n"
        "    first line\n"
        "      second line\n"
        "-- Configuring incomplete, errors occurred!\n");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0].text, "first line\n  second line");
}

TEST(CMakeMessages, BlankLineInsideBlockKeepsBothHalves) {
    const auto messages = parse_cmake_messages(
        "CMake Error at CMakeLists.txt:2 (message):\n"
        "  first half\n"
        "\n"
        "  second half\n"
        "\n"
        "\n"
        "-- Configuring incomplete, errors occurred!\n");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0].text, "first half\n\nsecond half");
}

void expect_severity_at_f3(std::string_view header, CMakeSeverity severity) {
    const auto messages = parse_cmake_messages(std::string(header) + "\n  text\n");
    ASSERT_EQ(messages.size(), 1U) << header;
    EXPECT_EQ(messages[0].severity, severity) << header;
    EXPECT_EQ(messages[0].file, std::optional<std::string>("f")) << header;
    EXPECT_EQ(messages[0].line, std::optional<int>(3)) << header;
    EXPECT_EQ(messages[0].text, "text") << header;
}

TEST(CMakeMessages, WarningDevWarningAndDeprecationSeverities) {
    expect_severity_at_f3("CMake Warning at f:3 (message):", CMakeSeverity::Warning);
    expect_severity_at_f3("CMake Warning (dev) at f:3 (project):", CMakeSeverity::Warning);
    expect_severity_at_f3("CMake Deprecation Warning at f:3 (cmake_minimum_required):", CMakeSeverity::Deprecation);
}

TEST(CMakeMessages, AnyWordInParenthesesAfterWarningIsAWarningExceptDeprecated) {
    expect_severity_at_f3("CMake Warning (author) at f:3 (message):", CMakeSeverity::Warning);
    expect_severity_at_f3("CMake Warning (deprecated) at f:3 (cmake_minimum_required):", CMakeSeverity::Deprecation);
}

TEST(CMakeMessages, AnyWordInParenthesesAfterErrorIsAnError) {
    expect_severity_at_f3("CMake Error (dev) at f:3 (project):", CMakeSeverity::Error);
}

TEST(CMakeMessages, ErrorWithoutLocationHasNoFileNoLine) {
    const auto messages = parse_cmake_messages("CMake Error: The source directory \"/x\" does not exist.\n");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0].severity, CMakeSeverity::Error);
    EXPECT_EQ(messages[0].file, std::nullopt);
    EXPECT_EQ(messages[0].line, std::nullopt);
    EXPECT_EQ(messages[0].text, "The source directory \"/x\" does not exist.");
}

TEST(CMakeMessages, OutputWithoutMessageGivesEmptyList) {
    EXPECT_TRUE(parse_cmake_messages("-- The CXX compiler identification is GNU 14.2.0\n"
                                     "-- Configuring incomplete, errors occurred!\n")
                    .empty());
    EXPECT_TRUE(parse_cmake_messages("").empty());
}

TEST(CMakeMessages, MessagesKeepOutputOrder) {
    const auto messages = parse_cmake_messages(
        "-- The CXX compiler identification is GNU 14.2.0\n"
        "CMake Error at a:1 (x):\n"
        "  one\n"
        "\n"
        "CMake Warning at b:2 (message):\n"
        "  two\n"
        "\n"
        "CMake Error at c:3 (y):\n"
        "  three\n"
        "-- Configuring incomplete, errors occurred!\n");
    ASSERT_EQ(messages.size(), 3U);
    EXPECT_EQ(messages[0], (CMakeMessage{CMakeSeverity::Error, "a", 1, "one"}));
    EXPECT_EQ(messages[1], (CMakeMessage{CMakeSeverity::Warning, "b", 2, "two"}));
    EXPECT_EQ(messages[2], (CMakeMessage{CMakeSeverity::Error, "c", 3, "three"}));
}

TEST(CMakeMessages, CallStackBelongsToTheMessageText) {
    const auto messages = parse_cmake_messages(
        "CMake Warning at sub/helper.cmake:4 (message):\n"
        "  careful\n"
        "Call Stack (most recent call first):\n"
        "  CMakeLists.txt:7 (include)\n"
        "\n"
        "\n"
        "-- Configuring done\n");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0].text,
              "careful\n"
              "Call Stack (most recent call first):\n"
              "  CMakeLists.txt:7 (include)");
}

TEST(CMakeMessages, RelativeFileLocationIsUnderTheSourceFolder) {
    const CMakeMessage message{CMakeSeverity::Error, "src/CMakeLists.txt", 12, "text"};
    EXPECT_EQ(message_location(message, "/p"), std::optional<std::filesystem::path>("/p/src/CMakeLists.txt"));
}

TEST(CMakeMessages, AbsoluteFileLocationIsTheFile) {
    const auto absolute = std::filesystem::current_path().root_path() / "q" / "x.cmake";
    const CMakeMessage message{CMakeSeverity::Warning, absolute.generic_string(), 1, "text"};
    EXPECT_EQ(message_location(message, "/p"), std::optional<std::filesystem::path>(absolute));
}

TEST(CMakeMessages, MessageWithoutFileHasNoLocation) {
    const CMakeMessage message{CMakeSeverity::Error, std::nullopt, std::nullopt, "text"};
    EXPECT_EQ(message_location(message, "/p"), std::nullopt);
}

}  // namespace
