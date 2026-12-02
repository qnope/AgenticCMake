#include "cmake/configure_command.h"

#include <algorithm>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::cmake {

ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache) {
    const auto found = std::ranges::find(cache, std::string("CMAKE_COMMAND"), &CacheEntry::name);
    return {.program = found == cache.end() ? std::string("cmake") : found->value, .arguments = {build.string()}};
}

ConfigureCommand configure_command_for_source(const std::filesystem::path& source) {
    return {.program = "cmake", .arguments = {"-S", source.string(), "-B", (source / "build").string()}};
}

}  // namespace agentic_cmake::cmake
