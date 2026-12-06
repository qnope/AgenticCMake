#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "model/cache_variable_choices.h"

using agentic_cmake::cmake::CacheEntry;
using namespace agentic_cmake::model;

namespace {

using Strings = std::vector<std::string>;

const Strings BuildTypes{"Debug", "Release", "RelWithDebInfo", "MinSizeRel"};

}  // namespace

TEST(CacheVariableChoices, CacheEntryWithStringsGivesThemInOrder) {
    const std::vector<CacheEntry> cache{{.name = "MY_MODE", .type = "STRING", .value = "b", .strings = {"c", "a", "b"}}};
    EXPECT_EQ(cache_variable_choices("MY_MODE", cache), (Strings{"c", "a", "b"}));
}

TEST(CacheVariableChoices, CacheStringsOfBuildTypeComeBeforeTheKnownBuildTypes) {
    const std::vector<CacheEntry> cache{{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .strings = {"Debug", "Asan"}}};
    EXPECT_EQ(cache_variable_choices("CMAKE_BUILD_TYPE", cache), (Strings{"Debug", "Asan"}));
}

TEST(CacheVariableChoices, BuildTypeWithoutCacheGivesTheFourBuildTypes) {
    EXPECT_EQ(cache_variable_choices("CMAKE_BUILD_TYPE", {}), BuildTypes);
}

TEST(CacheVariableChoices, BuildTypeWithCacheEntryWithoutStringsGivesTheFourBuildTypes) {
    const std::vector<CacheEntry> cache{{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"}};
    EXPECT_EQ(cache_variable_choices("CMAKE_BUILD_TYPE", cache), BuildTypes);
}

TEST(CacheVariableChoices, CustomNameGivesNone) {
    const std::vector<CacheEntry> cache{{.name = "OTHER", .type = "STRING", .strings = {"x"}}};
    EXPECT_TRUE(cache_variable_choices("MY_NAME", cache).empty());
}

TEST(CacheVariableEditor, ChoicesGiveAComboBoxEvenForBool) {
    EXPECT_EQ(cache_variable_editor({"a"}, "BOOL"), ValueEditor::ComboBox);
    EXPECT_EQ(cache_variable_editor({"a"}, ""), ValueEditor::ComboBox);
}

TEST(CacheVariableEditor, BoolWithoutChoicesGivesACheckBox) {
    EXPECT_EQ(cache_variable_editor({}, "BOOL"), ValueEditor::CheckBox);
}

TEST(CacheVariableEditor, OtherTypesWithoutChoicesGiveATextField) {
    for (const std::string type : {"", "STRING", "PATH", "FILEPATH"}) {
        EXPECT_EQ(cache_variable_editor({}, type), ValueEditor::LineEdit) << type;
    }
}

TEST(CacheVariableDefaultType, BuildTypeIsString) {
    EXPECT_EQ(default_cache_variable_type("CMAKE_BUILD_TYPE", {}), std::optional<std::string>{"STRING"});
}

TEST(CacheVariableDefaultType, SharedLibsAndCompileCommandsAreBool) {
    EXPECT_EQ(default_cache_variable_type("BUILD_SHARED_LIBS", {}), std::optional<std::string>{"BOOL"});
    EXPECT_EQ(default_cache_variable_type("CMAKE_EXPORT_COMPILE_COMMANDS", {}), std::optional<std::string>{"BOOL"});
}

TEST(CacheVariableDefaultType, KnownNameKeepsItsTypeOverTheCache) {
    const std::vector<CacheEntry> cache{{.name = "BUILD_SHARED_LIBS", .type = "STRING"}};
    EXPECT_EQ(default_cache_variable_type("BUILD_SHARED_LIBS", cache), std::optional<std::string>{"BOOL"});
}

TEST(CacheVariableDefaultType, CacheEntryGivesItsType) {
    const std::vector<CacheEntry> cache{{.name = "MY_PATH", .type = "PATH"}};
    EXPECT_EQ(default_cache_variable_type("MY_PATH", cache), std::optional<std::string>{"PATH"});
}

TEST(CacheVariableDefaultType, UnknownNameGivesNoType) {
    const std::vector<CacheEntry> cache{{.name = "MY_PATH", .type = "PATH"}};
    EXPECT_EQ(default_cache_variable_type("OTHER", cache), std::nullopt);
}

TEST(CacheVariableSuggestions, NoCacheGivesTheThreeKnownNames) {
    EXPECT_EQ(cache_variable_suggestions({}),
              (Strings{"CMAKE_BUILD_TYPE", "BUILD_SHARED_LIBS", "CMAKE_EXPORT_COMPILE_COMMANDS"}));
}

TEST(CacheVariableSuggestions, KnownNamesFirstThenCacheNamesSortedOnceEachWithoutInternalOrStatic) {
    const std::vector<CacheEntry> cache{{.name = "ZED", .type = "STRING"},
                                        {.name = "CMAKE_BUILD_TYPE", .type = "STRING"},
                                        {.name = "CMAKE_COMMAND", .type = "INTERNAL"},
                                        {.name = "ALPHA", .type = "BOOL"},
                                        {.name = "FROZEN", .type = "STATIC"},
                                        {.name = "ALPHA", .type = "BOOL"},
                                        {.name = "MY_OPTION", .type = "BOOL"}};
    EXPECT_EQ(cache_variable_suggestions(cache),
              (Strings{"CMAKE_BUILD_TYPE", "BUILD_SHARED_LIBS", "CMAKE_EXPORT_COMPILE_COMMANDS", "ALPHA",
                       "MY_OPTION", "ZED"}));
}
