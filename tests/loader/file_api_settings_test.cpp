#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "loader/file_api_settings.h"
#include "model/target_settings.h"

namespace agentic_cmake::loader {
namespace {

using model::SettingValue;
using nlohmann::json;

// Values with no visibility, as the File API gives them.
std::vector<SettingValue> values(const std::vector<std::string>& texts) {
    std::vector<SettingValue> result;
    for (const auto& text : texts) {
        result.push_back(SettingValue{.value = text, .visibility = model::Visibility::None});
    }
    return result;
}

const std::map<std::string, std::string> TargetNames{
    {"core::@6890427a1f51a3e7e1df", "core"},
    {"iface::@6890427a1f51a3e7e1df", "iface"},
    {"@cmake_cxx_std::@9cfed6ed9920a6dc9a63", "@cmake_cxx_std"},
};

// The compile groups of a target with a C++ and a C source, as cmake 4.5 writes them.
const json TwoCompileGroups = json::parse(R"({
    "type": "STATIC_LIBRARY",
    "compileGroups": [
        {"compileCommandFragments": [{"fragment": "-std=gnu++26"}, {"backtrace": 2, "fragment": "-Wall"}],
         "defines": [{"backtrace": 3, "define": "ONLY_CORE"}, {"backtrace": 3, "define": "SHARED=1"}],
         "includes": [{"backtrace": 4, "path": "/src/inc"}],
         "language": "CXX", "languageStandard": {"backtraces": [5], "standard": "26"}, "sourceIndexes": [0]},
        {"compileCommandFragments": [{"backtrace": 2, "fragment": "-Wall"}, {"fragment": " -O1 "}],
         "defines": [{"backtrace": 3, "define": "SHARED=1"}, {"backtrace": 3, "define": "C_ONLY"}],
         "includes": [{"backtrace": 4, "path": "/src/inc"}, {"path": "/src/c_inc"}],
         "language": "C", "sourceIndexes": [1]}
    ],
    "sources": []
})");

TEST(FileApiSettings, CompileGroupsGiveEachValueOnceInFirstAppearanceOrder) {
    const auto settings = read_effective_settings(TwoCompileGroups, TargetNames);

    EXPECT_EQ(settings.compile_features, values({"CXX 26"}));
    EXPECT_EQ(settings.compile_definitions, values({"ONLY_CORE", "SHARED=1", "C_ONLY"}));
    EXPECT_EQ(settings.include_directories, values({"/src/inc", "/src/c_inc"}));
    EXPECT_EQ(settings.compile_options, values({"-std=gnu++26", "-Wall", "-O1"}));
}

TEST(FileApiSettings, TargetWithoutCompileGroupsHasEmptyCompileSettings) {
    const auto reply_target = json::parse(R"({"type": "INTERFACE_LIBRARY", "sources": []})");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings, model::TargetSettings{});
}

TEST(FileApiSettings, SourcesGiveTheirPaths) {
    const auto reply_target = json::parse(R"({
        "type": "STATIC_LIBRARY",
        "sources": [{"backtrace": 1, "compileGroupIndex": 0, "path": "core.cpp"},
                    {"backtrace": 1, "path": "include/core.h"},
                    {"backtrace": 1, "compileGroupIndex": 1, "path": "c2.c"}]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.sources, values({"core.cpp", "include/core.h", "c2.c"}));
}

TEST(FileApiSettings, SourcesLeaveOutTheFilesThatTheBuildGenerates) {
    const auto reply_target = json::parse(R"({
        "type": "EXECUTABLE",
        "sources": [{"backtrace": 1, "compileGroupIndex": 0, "path": "main.cpp"},
                    {"compileGroupIndex": 0, "isGenerated": true,
                     "path": "build/app_autogen/mocs_compilation.cpp"},
                    {"isGenerated": true, "path": "build/app_autogen/include/ui_main_window.h"},
                    {"compileGroupIndex": 0, "isGenerated": true, "path": "build/qrc_res.cpp"}]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.sources, values({"main.cpp"}));
}

TEST(FileApiSettings, SourcesKeepTheFilesMarkedNotGenerated) {
    const auto reply_target = json::parse(R"({
        "type": "EXECUTABLE",
        "sources": [{"isGenerated": false, "path": "main.cpp"}, {"path": "window.cpp"}]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.sources, values({"main.cpp", "window.cpp"}));
}

TEST(FileApiSettings, LinkLibrariesGiveTargetsAndFragmentsOnceWithoutFlags) {
    const auto reply_target = json::parse(R"({
        "type": "EXECUTABLE",
        "linkLibraries": [
            {"backtrace": 2, "id": "core::@6890427a1f51a3e7e1df"},
            {"backtrace": 3, "fragment": "dl", "fromDependency": {"id": "iface::@6890427a1f51a3e7e1df"}},
            {"backtrace": 2, "id": "iface::@6890427a1f51a3e7e1df"},
            {"backtrace": 2, "fragment": "-pthread"},
            {"backtrace": 2, "fragment": "m"},
            {"backtrace": 2, "id": "core::@6890427a1f51a3e7e1df"},
            {"backtrace": 2, "fragment": "m"}
        ]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.links, values({"core", "dl", "iface", "m"}));
}

TEST(FileApiSettings, LinkLibrariesLeaveOutTheTargetsThatCMakeAddsOnItsOwn) {
    const auto reply_target = json::parse(R"({
        "type": "EXECUTABLE",
        "linkLibraries": [
            {"id": "@cmake_cxx_std::@9cfed6ed9920a6dc9a63"},
            {"backtrace": 2, "id": "core::@6890427a1f51a3e7e1df"},
            {"fragment": "@internal"}
        ]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.links, values({"core"}));
}

TEST(FileApiSettings, PrecompileHeadersGiveTheirHeadersInOrder) {
    const auto reply_target = json::parse(R"({
        "type": "STATIC_LIBRARY",
        "compileGroups": [
            {"language": "CXX", "sourceIndexes": [0],
             "precompileHeaders": [{"backtrace": 2, "header": "/p/a.h"}, {"backtrace": 2, "header": "/p/b.h"}]}
        ]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.precompile_headers, values({"/p/a.h", "/p/b.h"}));
}

TEST(FileApiSettings, PrecompileHeaderListedInTwoCompileGroupsIsGivenOnce) {
    const auto reply_target = json::parse(R"({
        "type": "STATIC_LIBRARY",
        "compileGroups": [
            {"language": "CXX", "sourceIndexes": [0], "precompileHeaders": [{"header": "/p/pch.h"}]},
            {"language": "C", "sourceIndexes": [1], "precompileHeaders": [{"header": "/p/pch.h"}]},
            {"language": "CXX", "sourceIndexes": [2], "precompileHeaders": [{"header": "/p/other.h"}]}
        ]
    })");

    const auto settings = read_effective_settings(reply_target, TargetNames);

    EXPECT_EQ(settings.precompile_headers, values({"/p/pch.h", "/p/other.h"}));
}

TEST(FileApiSettings, CompileGroupsWithoutPrecompileHeadersGiveNoPrecompileHeader) {
    const auto settings = read_effective_settings(TwoCompileGroups, TargetNames);

    EXPECT_EQ(settings.precompile_headers, values({}));
}

}  // namespace
}  // namespace agentic_cmake::loader
