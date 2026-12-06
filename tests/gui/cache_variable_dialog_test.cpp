#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "gui/cache_variable_dialog.h"
#include "gui/choice_list.h"
#include "model/cache_variable_choices.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::model::ValueEditor;
using namespace agentic_cmake::gui;

namespace {

using Strings = std::vector<std::string>;

std::vector<CacheEntry> cache_with_my_option() { return {{.name = "MY_OPTION", .type = "BOOL", .value = "ON"}}; }

CacheVariableForm edit_form(CacheVariableFields fields, bool own) {
    return CacheVariableForm::edit(std::move(fields), own, {});
}

Strings item_texts(const std::vector<ChoiceItem>& items) {
    Strings texts;
    for (const auto& item : items) {
        texts.push_back(item.text);
    }
    return texts;
}

}  // namespace

TEST(CacheVariableForm, AddModeHasEmptyFieldsAndOkDisabled) {
    const auto form = CacheVariableForm::add({});
    EXPECT_EQ(form.fields(), (CacheVariableFields{}));
    EXPECT_TRUE(form.name_editable());
    EXPECT_FALSE(form.ok_enabled());
    EXPECT_EQ(form.value_editor(), ValueEditor::LineEdit);
}

TEST(CacheVariableForm, SuggestionsComeFromTheCache) {
    const auto form = CacheVariableForm::add(cache_with_my_option());
    EXPECT_EQ(form.name_suggestions(),
              (Strings{"CMAKE_BUILD_TYPE", "BUILD_SHARED_LIBS", "CMAKE_EXPORT_COMPILE_COMMANDS", "MY_OPTION"}));
}

TEST(CacheVariableForm, TypeChoicesAreNoneThenTheFourTypes) {
    EXPECT_EQ(CacheVariableForm::add({}).type_choices(), (Strings{"", "BOOL", "STRING", "PATH", "FILEPATH"}));
}

TEST(CacheVariableForm, AnUnknownTypeIsAnExtraTypeChoice) {
    const auto form = edit_form({.name = "X", .type = "UNINITIALIZED", .value = "1"}, true);
    EXPECT_EQ(form.type_choices(), (Strings{"", "BOOL", "STRING", "PATH", "FILEPATH", "UNINITIALIZED"}));
}

TEST(CacheVariableForm, OkDisabledWhileTheNameIsEmptyOrBlank) {
    auto form = CacheVariableForm::add({});
    form.set_name("  ");
    EXPECT_FALSE(form.ok_enabled());
    form.set_name("X");
    EXPECT_TRUE(form.ok_enabled());
    form.set_name("");
    EXPECT_FALSE(form.ok_enabled());
}

TEST(CacheVariableForm, PickedBuildTypeSetsStringAndAComboOfTheBuildTypes) {
    auto form = CacheVariableForm::add(cache_with_my_option());
    form.set_name("CMAKE_BUILD_TYPE");
    EXPECT_EQ(form.fields().type, "STRING");
    EXPECT_EQ(form.value_editor(), ValueEditor::ComboBox);
    const auto items = form.value_items();
    EXPECT_EQ(item_texts(items), (Strings{"Debug", "Release", "RelWithDebInfo", "MinSizeRel"}));
    EXPECT_TRUE(items.front().checked);
    EXPECT_EQ(form.result().value, "Debug");
}

TEST(CacheVariableForm, PickedBuildTypeKeepsAValueTheUserSet) {
    auto form = CacheVariableForm::add(cache_with_my_option());
    form.set_name("CMAKE_BUILD_TYPE");
    form.set_value("Release");
    form.set_name("CMAKE_BUILD_TYPE");
    EXPECT_EQ(form.result().value, "Release");
}

TEST(CacheVariableForm, CurrentValueNotAmongTheChoicesIsAFirstCheckedItem) {
    const auto form = edit_form({.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Coverage"}, true);
    const auto items = form.value_items();
    EXPECT_EQ(item_texts(items), (Strings{"Coverage", "Debug", "Release", "RelWithDebInfo", "MinSizeRel"}));
    EXPECT_TRUE(items.front().checked);
}

TEST(CacheVariableForm, PickedNameSetsItsDefaultTypeUntilTheUserChoosesAType) {
    auto form = CacheVariableForm::add(cache_with_my_option());
    form.set_name("MY_OPTION");
    EXPECT_EQ(form.fields().type, "BOOL");
    form.set_name("CUSTOM");
    EXPECT_EQ(form.fields().type, "");
    form.choose_type("PATH");
    form.set_name("BUILD_SHARED_LIBS");
    EXPECT_EQ(form.fields().type, "PATH");
}

TEST(CacheVariableForm, BoolTypeOnACustomNameGivesACheckBoxOnOff) {
    auto form = CacheVariableForm::add({});
    form.set_name("CUSTOM");
    form.choose_type("BOOL");
    EXPECT_EQ(form.value_editor(), ValueEditor::CheckBox);
    EXPECT_FALSE(form.value_checked());
    EXPECT_EQ(form.result().value, "OFF");
    form.set_checked(true);
    EXPECT_TRUE(form.value_checked());
    EXPECT_EQ(form.result().value, "ON");
    form.set_checked(false);
    EXPECT_EQ(form.result().value, "OFF");
}

TEST(CacheVariableForm, ValuesTrueForCMakeAreChecked) {
    for (const std::string value : {"ON", "on", "TRUE", "true", "yes", "Y", "y", "1"}) {
        const auto form = edit_form({.name = "B", .type = "BOOL", .value = value}, true);
        EXPECT_TRUE(form.value_checked()) << value;
        EXPECT_EQ(form.result().value, "ON") << value;
    }
}

TEST(CacheVariableForm, OtherValuesAreUnchecked) {
    for (const std::string value : {"OFF", "false", "0", "no", "", "2", "maybe"}) {
        EXPECT_FALSE(edit_form({.name = "B", .type = "BOOL", .value = value}, true).value_checked()) << value;
    }
}

TEST(CacheVariableForm, TextTypeGivesALineEditWithTheTypedValue) {
    auto form = CacheVariableForm::add({});
    form.set_name("MY_DIR");
    form.choose_type("PATH");
    form.set_value("/opt/x");
    EXPECT_EQ(form.value_editor(), ValueEditor::LineEdit);
    EXPECT_EQ(form.result(), (CacheVariableFields{.name = "MY_DIR", .type = "PATH", .value = "/opt/x"}));
}

TEST(CacheVariableForm, ResultNameHasNoSurroundingSpaces) {
    auto form = CacheVariableForm::add({});
    form.set_name("  MY_NAME ");
    EXPECT_EQ(form.result().name, "MY_NAME");
}

TEST(CacheVariableForm, EditModeIsFilledWithTheVariable) {
    const auto form = edit_form({.name = "BUILD_SHARED_LIBS", .type = "BOOL", .value = "ON"}, true);
    EXPECT_EQ(form.fields(), (CacheVariableFields{.name = "BUILD_SHARED_LIBS", .type = "BOOL", .value = "ON"}));
    EXPECT_TRUE(form.ok_enabled());
    EXPECT_TRUE(form.value_checked());
}

TEST(CacheVariableForm, EditModeKeepsNoTypeWhenTheNameChanges) {
    auto form = edit_form({.name = "X", .type = "", .value = "v"}, true);
    form.set_name("CMAKE_BUILD_TYPE");
    EXPECT_EQ(form.fields().type, "");
}

TEST(CacheVariableForm, NameIsEditableOnlyForAnOwnVariable) {
    EXPECT_TRUE(edit_form({.name = "X", .type = "", .value = "v"}, true).name_editable());
    EXPECT_FALSE(edit_form({.name = "X", .type = "", .value = "v"}, false).name_editable());
}

TEST(CacheVariableForm, ValueEditorFollowsTheTypeAtOnce) {
    auto form = edit_form({.name = "X", .type = "BOOL", .value = "ON"}, true);
    EXPECT_EQ(form.value_editor(), ValueEditor::CheckBox);
    form.choose_type("STRING");
    EXPECT_EQ(form.value_editor(), ValueEditor::LineEdit);
    EXPECT_EQ(form.result().value, "ON");
}
