#include "presets/preset_inheritance.h"
#include "presets/preset_macros.h"
#include "presets/presets_file.h"

#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::Json;

// A process environment that holds only `variables`.
presets::EnvironmentLookup process_environment(std::map<std::string, std::string, std::less<>> variables) {
    return [variables = std::move(variables)](std::string_view name) -> std::optional<std::string> {
        const auto found = variables.find(name);
        return found == variables.end() ? std::nullopt : std::optional<std::string>{found->second};
    };
}

presets::ResolvedValues environment_of(const std::vector<std::pair<std::string, std::string>>& entries) {
    presets::ResolvedValues values;
    for (const auto& [key, value] : entries) {
        values.values.push_back(presets::ResolvedValue{.key = key, .value = value, .origin = "dev"});
    }
    return values;
}

presets::MacroContext linux_context() {
    return presets::MacroContext{.source_dir = "/src/app",
                                 .file_dir = "/src/app/cmake",
                                 .preset_name = "dev",
                                 .generator = "Ninja",
                                 .host_system_name = "Linux",
                                 .environment = environment_of({{"FLAVOR", "preset-flavor"}}),
                                 .process_environment = process_environment({{"FLAVOR", "process-flavor"},
                                                                             {"HOME", "/home/me"}})};
}

std::vector<presets::Preset> presets_of(const std::string& array) {
    std::vector<presets::Preset> list;
    for (const Json& fields : Json::parse(array)) {
        list.push_back(presets::Preset{.name = fields.at("name").get<std::string>(), .fields = fields});
    }
    return list;
}

presets::MacroHost linux_host() {
    return presets::MacroHost{.source_dir = "/src/app",
                              .file_dir = "/src/app",
                              .host_system_name = "Linux",
                              .process_environment = process_environment({{"FLAVOR", "process-flavor"}})};
}

} // namespace

TEST(PresetMacros, EachSourceMacroIsReplaced) {
    EXPECT_EQ(presets::expand_macros("${sourceDir}|${sourceParentDir}|${sourceDirName}", linux_context()),
              "/src/app|/src|app");
}

TEST(PresetMacros, ThePresetAndGeneratorMacrosAreReplaced) {
    EXPECT_EQ(presets::expand_macros("${presetName}-${generator}-${hostSystemName}", linux_context()),
              "dev-Ninja-Linux");
}

TEST(PresetMacros, FileDirIsTheFolderOfThePresetsFile) {
    EXPECT_EQ(presets::expand_macros("${fileDir}/toolchain.cmake", linux_context()), "/src/app/cmake/toolchain.cmake");
}

TEST(PresetMacros, DollarIsADollarSign) {
    EXPECT_EQ(presets::expand_macros("${dollar}{sourceDir}", linux_context()), "${sourceDir}");
}

TEST(PresetMacros, PathListSepIsAColonOutsideWindowsAndASemicolonOnWindows) {
    auto context = linux_context();
    EXPECT_EQ(presets::expand_macros("a${pathListSep}b", context), "a:b");

    context.host_system_name = "Windows";
    EXPECT_EQ(presets::expand_macros("a${pathListSep}b", context), "a;b");
}

TEST(PresetMacros, EnvTakesThePresetEnvironmentBeforeTheProcessEnvironment) {
    EXPECT_EQ(presets::expand_macros("$env{FLAVOR}:$env{HOME}", linux_context()), "preset-flavor:/home/me");
}

TEST(PresetMacros, PenvTakesOnlyTheProcessEnvironment) {
    EXPECT_EQ(presets::expand_macros("$penv{FLAVOR}", linux_context()), "process-flavor");
}

TEST(PresetMacros, AnUnsetVariableIsEmpty) {
    EXPECT_EQ(presets::expand_macros("[$env{MISSING}][$penv{MISSING}]", linux_context()), "[][]");
}

TEST(PresetMacros, AnUnknownMacroIsLeftAsItIs) {
    EXPECT_EQ(presets::expand_macros("${unknown}/$vendor{x}/${sourceDir", linux_context()),
              "${unknown}/$vendor{x}/${sourceDir");
}

TEST(PresetMacros, TheBinaryDirOfAPresetIsExpanded) {
    const auto presets_list = presets_of(R"([{"name": "dev", "binaryDir": "${sourceDir}/build/${presetName}"}])");

    const auto binary_dir = presets::resolve_binary_dir(presets_list, "dev", linux_host());

    ASSERT_TRUE(binary_dir.has_value()) << binary_dir.error();
    EXPECT_EQ(*binary_dir, "/src/app/build/dev");
}

TEST(PresetMacros, AnInheritedRelativeBinaryDirIsUnderTheSourceFolderWithThePresetEnvironment) {
    const auto presets_list = presets_of(R"([
      {"name": "base", "hidden": true, "binaryDir": "out/$env{FLAVOR}-${generator}", "generator": "Ninja"},
      {"name": "dev", "inherits": "base", "environment": {"FLAVOR": "debug"}}
    ])");

    const auto binary_dir = presets::resolve_binary_dir(presets_list, "dev", linux_host());

    ASSERT_TRUE(binary_dir.has_value()) << binary_dir.error();
    EXPECT_EQ(*binary_dir, "/src/app/out/debug-Ninja");
}

TEST(PresetMacros, APresetWithoutBinaryDirEvenInheritedGivesNoBinaryDir) {
    const auto presets_list = presets_of(R"([
      {"name": "base", "generator": "Ninja"},
      {"name": "dev", "inherits": "base"}
    ])");

    const auto binary_dir = presets::resolve_binary_dir(presets_list, "dev", linux_host());

    ASSERT_FALSE(binary_dir.has_value());
    EXPECT_EQ(binary_dir.error(), "no binaryDir");
}

TEST(PresetMacros, AnUnknownPresetGivesTheInheritanceError) {
    const auto binary_dir = presets::resolve_binary_dir(presets_of("[]"), "dev", linux_host());

    ASSERT_FALSE(binary_dir.has_value());
    EXPECT_NE(binary_dir.error().find("dev"), std::string::npos) << binary_dir.error();
}
