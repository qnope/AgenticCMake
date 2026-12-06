#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"

namespace {

using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::cmake::configure_command_for_source;
using agentic_cmake::cmake::run_configure;

// The script uses only syntax that both sh and cmd understand.
ConfigureCommand shell(std::string script) {
#ifdef _WIN32
    return {.program = "cmd", .arguments = {"/c", std::move(script)}};
#else
    return {.program = "/bin/sh", .arguments = {"-c", std::move(script)}};
#endif
}

std::filesystem::path fresh_dir(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "runner_test" / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

TEST(ConfigureRunner, NonZeroExitIsFailureWithOutput) {
    const auto result = run_configure(shell("echo boom && exit 1"));
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("boom"), std::string::npos);
}

TEST(ConfigureRunner, KeepsErrorStreamInOutput) {
    const auto result = run_configure(shell("echo oops 1>&2 && exit 2"));
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("oops"), std::string::npos);
}

TEST(ConfigureRunner, MissingProgramIsStartErrorNamingIt) {
    const auto result = run_configure({.program = "/no/such/agentic_cmake_program", .arguments = {}});
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("/no/such/agentic_cmake_program"), std::string::npos);
}

TEST(ConfigureRunner, ZeroExitIsSuccessWithOutput) {
    const auto result = run_configure(shell("echo fine && exit 0"));
    ASSERT_TRUE(result.has_value());
    EXPECT_NE(result->find("fine"), std::string::npos);
}

TEST(ConfigureRunner, RunsInTheWorkingFolder) {
    const auto folder = fresh_dir("working_folder");
    std::ofstream(folder / "marker_in_working_folder.txt") << "here\n";
#ifdef _WIN32
    auto command = shell("dir /b");
#else
    auto command = shell("ls");
#endif
    command.working_folder = folder;
    const auto result = run_configure(command);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_NE(result->find("marker_in_working_folder.txt"), std::string::npos);
}

TEST(ConfigureRunner, RealCMakeConfiguresSourceWithoutBuildFolder) {
    const auto source = fresh_dir("tiny");
    std::ofstream(source / "CMakeLists.txt") << "cmake_minimum_required(VERSION 3.20)\nproject(tiny LANGUAGES NONE)\n";
    const auto result = run_configure(configure_command_for_source(source));
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(std::filesystem::exists(source / "build" / "CMakeCache.txt"));
}

TEST(ConfigureRunner, RealCMakeSyntaxErrorIsFailureWithCMakeMessage) {
    const auto source = fresh_dir("broken");
    std::ofstream(source / "CMakeLists.txt") << "cmake_minimum_required(VERSION 3.20)\nproject(broken LANGUAGES NONE\n";
    const auto result = run_configure(configure_command_for_source(source));
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("CMake Error"), std::string::npos);
}

} // namespace
