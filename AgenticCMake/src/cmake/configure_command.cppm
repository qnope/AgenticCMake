module;

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

export module agentic_cmake.cmake.configure_command;

import agentic_cmake.cmake.cmake_cache;

export namespace agentic_cmake::cmake {

// A program and its arguments, run without a shell.
struct ConfigureCommand {
    std::string program;
    std::vector<std::string> arguments;
};

// Reconfigures an existing build folder with the cmake that created its cache.
ConfigureCommand configure_command_for_build(const std::filesystem::path& build, const std::vector<CacheEntry>& cache) {
    const auto found = std::ranges::find(cache, std::string("CMAKE_COMMAND"), &CacheEntry::name);
    return {.program = found == cache.end() ? std::string("cmake") : found->value, .arguments = {build.string()}};
}

// Configures a source folder into <source>/build with the cmake of the PATH.
ConfigureCommand configure_command_for_source(const std::filesystem::path& source) {
    return {.program = "cmake", .arguments = {"-S", source.string(), "-B", (source / "build").string()}};
}

} // namespace agentic_cmake::cmake
