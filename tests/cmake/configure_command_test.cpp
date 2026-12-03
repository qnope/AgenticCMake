#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"

namespace {

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::configure_command_for_build;
using agentic_cmake::cmake::configure_command_for_source;

TEST(ConfigureCommand, ReconfiguresBuildFolderWithCacheCMake) {
    const std::vector<CacheEntry> cache{
        {.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"},
        {.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/opt/cmake/bin/cmake"}};
    const auto command = configure_command_for_build("/b", cache);
    EXPECT_EQ(command.program, "/opt/cmake/bin/cmake");
    EXPECT_EQ(command.arguments, (std::vector<std::string>{"/b"}));
}

TEST(ConfigureCommand, ConfiguresSourceIntoDefaultBuildFolder) {
    const auto command = configure_command_for_source("/s");
    EXPECT_EQ(command.program, "cmake");
    const auto build = (std::filesystem::path("/s") / "build").string();
    EXPECT_EQ(command.arguments, (std::vector<std::string>{"-S", "/s", "-B", build}));
}

TEST(ConfigureCommand, ReconfigureWithChangesAddsDefineArguments) {
    const std::vector<CacheEntry> cache{{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/opt/cmake"}};
    const std::vector<CacheEntry> changes{{.name = "A", .type = "BOOL", .value = "ON"},
                                          {.name = "B", .type = "STRING", .value = "a b"}};
    const auto command = configure_command_for_build("/b", cache, changes);
    EXPECT_EQ(command.program, "/opt/cmake");
    EXPECT_EQ(command.arguments, (std::vector<std::string>{"-DA:BOOL=ON", "-DB:STRING=a b", "/b"}));
}

TEST(ConfigureCommand, ReconfigureWithoutChangesHasOnlyTheBuildFolder) {
    const std::vector<CacheEntry> cache{{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/opt/cmake"}};
    const auto command = configure_command_for_build("/b", cache, {});
    EXPECT_EQ(command.arguments, (std::vector<std::string>{"/b"}));
}

} // namespace
