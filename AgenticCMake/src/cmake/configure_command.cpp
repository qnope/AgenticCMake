#include "cmake/configure_command.h"

#include <algorithm>
#include <iterator>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::cmake {

namespace {

// The -D NAME:TYPE=VALUE arguments of the changes, followed by the other arguments.
std::vector<std::string> with_defines(const std::vector<CacheEntry>& changes, std::vector<std::string> rest) {
    std::vector<std::string> arguments;
    arguments.reserve(changes.size() + rest.size());
    for (const auto& change : changes) {
        arguments.push_back("-D" + change.name + ":" + change.type + "=" + change.value);
    }
    std::ranges::move(rest, std::back_inserter(arguments));
    return arguments;
}

}  // namespace

ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache) {
    return configure_command_for_build(build, cache, {});
}

ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache,
                                             const std::vector<CacheEntry>& changes) {
    const auto found = std::ranges::find(cache, std::string("CMAKE_COMMAND"), &CacheEntry::name);
    return {.program = found == cache.end() ? std::string("cmake") : found->value,
            .arguments = with_defines(changes, {build.string()})};
}

ConfigureCommand configure_command_for_new_build(const std::filesystem::path& source,
                                                 const std::filesystem::path& build,
                                                 const std::vector<CacheEntry>& changes) {
    return {.program = "cmake", .arguments = with_defines(changes, {"-S", source.string(), "-B", build.string()})};
}

ConfigureCommand configure_command_for_source(const std::filesystem::path& source) {
    return {.program = "cmake", .arguments = {"-S", source.string(), "-B", (source / "build").string()}};
}

}  // namespace agentic_cmake::cmake
