#include "presets/cache_variable_edit.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace presets = agentic_cmake::presets;

namespace {

using presets::CacheVariable;
using presets::CacheVariableChange;

const std::string PresetsText = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "cacheVariables": {
        "FROM_BASE": "1"
      }
    },
    {
      "name": "dev",
      "inherits": "base",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1"
      },
      "binaryDir": "build/dev"
    },
    {
      "name": "bare",
      "binaryDir": "build/bare"
    }
  ]
}
)";

CacheVariableChange change(std::string preset, std::string old_name, std::string name,
                           std::optional<std::string> type, std::string value) {
    return CacheVariableChange{.preset = std::move(preset),
                               .old_name = std::move(old_name),
                               .variable = CacheVariable{.name = std::move(name),
                                                         .type = std::move(type),
                                                         .value = std::move(value)}};
}

// The text of PresetsText with the "cacheVariables" of "dev" replaced by `variables`.
std::string dev_with(const std::string& variables) {
    return R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "cacheVariables": {
        "FROM_BASE": "1"
      }
    },
    {
      "name": "dev",
      "inherits": "base",
      "cacheVariables": {
)" + variables + R"(
      },
      "binaryDir": "build/dev"
    },
    {
      "name": "bare",
      "binaryDir": "build/bare"
    }
  ]
}
)";
}

} // namespace

TEST(CacheVariableEdit, ANewNameWithNoTypeIsAppendedAsAString) {
    const auto text = presets::set_cache_variable(PresetsText, change("dev", "", "NEW", std::nullopt, "x"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1",
        "NEW": "x")"));
}

TEST(CacheVariableEdit, ANewNameWithATypeIsAppendedAsATypeAndValueObject) {
    const auto text = presets::set_cache_variable(PresetsText, change("dev", "", "SHARED", "BOOL", "ON"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1",
        "SHARED": {
          "type": "BOOL",
          "value": "ON"
        })"));
}

TEST(CacheVariableEdit, APresetWithNoCacheVariablesGetsOne) {
    const auto text = presets::set_cache_variable(PresetsText, change("bare", "", "A", std::nullopt, "1"));

    ASSERT_TRUE(text.has_value()) << text.error();
    const std::string bare_before = R"(      "name": "bare",
      "binaryDir": "build/bare"
    })";
    const std::string bare_after = R"(      "name": "bare",
      "binaryDir": "build/bare",
      "cacheVariables": {
        "A": "1"
      }
    })";
    std::string expected = PresetsText;
    expected.replace(expected.find(bare_before), bare_before.size(), bare_after);
    EXPECT_EQ(*text, expected);
}

TEST(CacheVariableEdit, AnExistingOwnNameIsReplacedInPlace) {
    const auto text =
        presets::set_cache_variable(PresetsText, change("dev", "", "CMAKE_BUILD_TYPE", "STRING", "Release"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "CMAKE_BUILD_TYPE": {
          "type": "STRING",
          "value": "Release"
        },
        "B": "1")"));
}

TEST(CacheVariableEdit, AnEditUnderTheSameNameReplacesItInPlace) {
    const auto text = presets::set_cache_variable(PresetsText, change("dev", "B", "B", std::nullopt, "2"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "CMAKE_BUILD_TYPE": "Debug",
        "B": "2")"));
}

TEST(CacheVariableEdit, ARenameReplacesTheOldEntryAtItsPosition) {
    const auto text = presets::set_cache_variable(
        PresetsText, change("dev", "CMAKE_BUILD_TYPE", "MY_TYPE", "STRING", "Release"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "MY_TYPE": {
          "type": "STRING",
          "value": "Release"
        },
        "B": "1")"));
}

TEST(CacheVariableEdit, ARenameToANameOfAnotherOwnEntryIsRefusedNamingIt) {
    const auto text =
        presets::set_cache_variable(PresetsText, change("dev", "CMAKE_BUILD_TYPE", "B", std::nullopt, "x"));

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("\"B\""), std::string::npos) << text.error();
}

TEST(CacheVariableEdit, AnEmptyNameIsRefused) {
    const auto added = presets::set_cache_variable(PresetsText, change("dev", "", "", std::nullopt, "x"));
    const auto renamed = presets::set_cache_variable(PresetsText, change("dev", "B", "", std::nullopt, "x"));

    ASSERT_FALSE(added.has_value());
    EXPECT_FALSE(added.error().empty());
    ASSERT_FALSE(renamed.has_value());
    EXPECT_FALSE(renamed.error().empty());
}

TEST(CacheVariableEdit, ARenameOfAnUnknownOldNameIsRefused) {
    const auto text = presets::set_cache_variable(PresetsText, change("dev", "MISSING", "X", std::nullopt, "x"));

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("MISSING"), std::string::npos) << text.error();
}

TEST(CacheVariableEdit, AnUnknownPresetIsRefused) {
    const auto text = presets::set_cache_variable(PresetsText, change("nope", "", "X", std::nullopt, "x"));

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("nope"), std::string::npos) << text.error();
}

TEST(CacheVariableEdit, AnEditOfAnInheritedVariableWritesItInTheChildOnly) {
    const auto text =
        presets::set_cache_variable(PresetsText, change("dev", "FROM_BASE", "FROM_BASE", std::nullopt, "2"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1",
        "FROM_BASE": "2")"));
}

TEST(CacheVariableEdit, ARemovalRemovesTheOwnEntry) {
    const auto text = presets::remove_cache_variable(PresetsText, "dev", "CMAKE_BUILD_TYPE");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, dev_with(R"(        "B": "1")"));
}

TEST(CacheVariableEdit, ARemovalOfTheLastEntryRemovesCacheVariables) {
    const auto text = presets::remove_cache_variable(PresetsText, "base", "FROM_BASE");

    ASSERT_TRUE(text.has_value()) << text.error();
    const std::string base_before = R"(      "hidden": true,
      "cacheVariables": {
        "FROM_BASE": "1"
      }
)";
    std::string expected = PresetsText;
    expected.replace(expected.find(base_before), base_before.size(), "      \"hidden\": true\n");
    EXPECT_EQ(*text, expected);
}

TEST(CacheVariableEdit, ARemovalOfANameThatIsNotOwnIsRefused) {
    const auto text = presets::remove_cache_variable(PresetsText, "dev", "FROM_BASE");

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("FROM_BASE"), std::string::npos) << text.error();
}
