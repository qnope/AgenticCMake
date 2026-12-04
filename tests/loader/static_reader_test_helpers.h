#pragma once

#include <expected>
#include <map>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/project.h"

// The helpers shared by the tests of the static reader.
namespace agentic_cmake::loader::static_reader_test {

using Files = std::map<std::string, std::string, std::less<>>;

// A reader of the in-memory `files`, by relative path; another path gives an error that names it.
inline FileReader memory_reader(Files files) {
    return [files = std::move(files)](std::string_view path) -> std::expected<std::string, std::string> {
        const auto found = files.find(path);
        if (found == files.end()) {
            return std::unexpected{"No file " + std::string{path}};
        }
        return found->second;
    };
}

inline StaticProject read(Files files) {
    auto result = read_project_statically(memory_reader(std::move(files)));
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or(StaticProject{});
}

inline model::Target target(const model::Project& project, const std::string& name) {
    const auto found = project.find_target(name);
    EXPECT_TRUE(found.has_value()) << name;
    return found.value_or(model::Target{});
}

inline bool has_target(const StaticProject& result, const std::string& name) {
    return result.project.find_target(name).has_value();
}

// The acceptance project of the spec (A1).
inline const Files DemoFiles{
    {"CMakeLists.txt",
     "project(demo)\n"
     "option(WITH_GUI \"\" ON)\n"
     "add_subdirectory(core)\n"
     "if(WITH_GUI)\n"
     "  add_executable(app main.cpp)\n"
     "endif()\n"
     "target_link_libraries(app PRIVATE core Qt6::Widgets)\n"
     "if(WIN32)\n"
     "  add_library(win STATIC w.cpp)\n"
     "endif()\n"},
    {"core/CMakeLists.txt", "add_library(core)\n"}};

}  // namespace agentic_cmake::loader::static_reader_test
