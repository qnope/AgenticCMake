#include "presets/preset_inheritance.h"
#include "presets/presets_file.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::Json;

std::vector<presets::Preset> presets_of(const std::string& array) {
    std::vector<presets::Preset> list;
    for (const Json& fields : Json::parse(array)) {
        list.push_back(presets::Preset{.name = fields.at("name").get<std::string>(), .fields = fields});
    }
    return list;
}

// Expects `values` to give `key` the value `value` from the preset `origin`.
void expect_value(const presets::ResolvedValues& values, const std::string& key, const Json& value,
                  const std::string& origin) {
    const auto found = values.find(key);
    ASSERT_TRUE(found.has_value()) << key << " is missing";
    EXPECT_EQ(found->value, value) << key;
    EXPECT_EQ(found->origin, origin) << key;
}

const std::string TwoParents = R"([
  {"name": "base", "hidden": true, "generator": "Ninja", "binaryDir": "base-dir", "toolset": "base-toolset"},
  {"name": "grand", "generator": "Unix Makefiles", "architecture": "x64", "toolset": "grand-toolset"},
  {"name": "middle", "inherits": "grand", "binaryDir": "middle-dir"},
  {"name": "child", "inherits": ["middle", "base"], "binaryDir": "child-dir"}
])";

} // namespace

TEST(PresetInheritance, AnOwnValueWinsOverAnInheritedOne) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "child");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->fields, "binaryDir", "child-dir", "child");
    expect_value(resolved->fields, "name", "child", "child");
}

TEST(PresetInheritance, InheritsAsAStringGivesTheParentValues) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "middle");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->fields, "binaryDir", "middle-dir", "middle");
    expect_value(resolved->fields, "generator", "Unix Makefiles", "grand");
    expect_value(resolved->fields, "architecture", "x64", "grand");
}

TEST(PresetInheritance, InheritsAsAListTakesTheFirstParentThatHasTheFieldDepthFirst) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "child");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    // "middle" has no generator, but its own parent "grand" comes before "base".
    expect_value(resolved->fields, "generator", "Unix Makefiles", "grand");
    expect_value(resolved->fields, "toolset", "grand-toolset", "grand");
    expect_value(resolved->fields, "architecture", "x64", "grand");
}

TEST(PresetInheritance, APresetWithoutInheritsHasOnlyItsOwnValues) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "grand");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->fields, "generator", "Unix Makefiles", "grand");
    EXPECT_FALSE(resolved->fields.find("binaryDir").has_value());
}

TEST(PresetInheritance, NameHiddenInheritsDisplayNameAndDescriptionAreNotInherited) {
    const auto list = presets_of(R"([
      {"name": "base", "hidden": true, "displayName": "Base", "description": "the base", "inherits": [],
       "generator": "Ninja"},
      {"name": "child", "inherits": "base"}
    ])");

    const auto resolved = presets::resolve_preset(list, "child");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->fields, "name", "child", "child");
    expect_value(resolved->fields, "inherits", "base", "child");
    expect_value(resolved->fields, "generator", "Ninja", "base");
    EXPECT_FALSE(resolved->fields.find("hidden").has_value());
    EXPECT_FALSE(resolved->fields.find("displayName").has_value());
    EXPECT_FALSE(resolved->fields.find("description").has_value());
}

TEST(PresetInheritance, CacheVariablesAndEnvironmentAreMergedPerEntryWithTheirOrigin) {
    const auto list = presets_of(R"([
      {"name": "base",
       "cacheVariables": {"CMAKE_BUILD_TYPE": "Release", "WARNINGS": {"type": "BOOL", "value": "ON"}},
       "environment": {"CC": "gcc", "CXX": "g++"}},
      {"name": "other", "cacheVariables": {"EXTRA": "1", "CMAKE_BUILD_TYPE": "MinSizeRel"},
       "environment": {"PATH_EXTRA": "/opt"}},
      {"name": "child", "inherits": ["base", "other"],
       "cacheVariables": {"CMAKE_BUILD_TYPE": "Debug"}, "environment": {"CXX": "clang++"}}
    ])");

    const auto resolved = presets::resolve_preset(list, "child");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->cache_variables, "CMAKE_BUILD_TYPE", "Debug", "child");
    expect_value(resolved->cache_variables, "WARNINGS", Json::parse(R"({"type": "BOOL", "value": "ON"})"), "base");
    expect_value(resolved->cache_variables, "EXTRA", "1", "other");
    expect_value(resolved->environment, "CXX", "clang++", "child");
    expect_value(resolved->environment, "CC", "gcc", "base");
    expect_value(resolved->environment, "PATH_EXTRA", "/opt", "other");
    EXPECT_FALSE(resolved->fields.find("cacheVariables").has_value());
    EXPECT_FALSE(resolved->fields.find("environment").has_value());
}

TEST(PresetInheritance, ResolvedValuesKeepOwnValuesFirstThenParentsInOrder) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "child");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    std::vector<std::string> keys;
    for (const presets::ResolvedValue& value : resolved->fields.values) {
        keys.push_back(value.key);
    }
    EXPECT_EQ(keys, (std::vector<std::string>{"name", "inherits", "binaryDir", "generator", "architecture",
                                              "toolset"}));
}

TEST(PresetInheritance, AnUnknownParentGivesAnErrorThatNamesIt) {
    const auto list = presets_of(R"([{"name": "child", "inherits": ["missing"]}])");

    const auto resolved = presets::resolve_preset(list, "child");

    ASSERT_FALSE(resolved.has_value());
    EXPECT_NE(resolved.error().find("missing"), std::string::npos) << resolved.error();
    EXPECT_NE(resolved.error().find("child"), std::string::npos) << resolved.error();
}

TEST(PresetInheritance, AnUnknownPresetGivesAnErrorThatNamesIt) {
    const auto resolved = presets::resolve_preset(presets_of(TwoParents), "nowhere");

    ASSERT_FALSE(resolved.has_value());
    EXPECT_NE(resolved.error().find("nowhere"), std::string::npos) << resolved.error();
}

TEST(PresetInheritance, ACycleGivesAnErrorThatNamesThePresetsOfTheCycle) {
    const auto list = presets_of(R"([
      {"name": "a", "inherits": "b"},
      {"name": "b", "inherits": ["c"]},
      {"name": "c", "inherits": "a"},
      {"name": "top", "inherits": "a"}
    ])");

    const auto resolved = presets::resolve_preset(list, "top");

    ASSERT_FALSE(resolved.has_value());
    EXPECT_NE(resolved.error().find("a -> b -> c -> a"), std::string::npos) << resolved.error();
}

TEST(PresetInheritance, APresetThatInheritsItselfIsACycle) {
    const auto list = presets_of(R"([{"name": "self", "inherits": "self"}])");

    const auto resolved = presets::resolve_preset(list, "self");

    ASSERT_FALSE(resolved.has_value());
    EXPECT_NE(resolved.error().find("self -> self"), std::string::npos) << resolved.error();
}

TEST(PresetInheritance, AParentReachedTwiceWithoutACycleIsNoError) {
    const auto list = presets_of(R"([
      {"name": "root", "generator": "Ninja"},
      {"name": "left", "inherits": "root"},
      {"name": "right", "inherits": "root"},
      {"name": "diamond", "inherits": ["left", "right"]}
    ])");

    const auto resolved = presets::resolve_preset(list, "diamond");

    ASSERT_TRUE(resolved.has_value()) << resolved.error();
    expect_value(resolved->fields, "generator", "Ninja", "root");
}
