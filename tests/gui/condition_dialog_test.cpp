#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "gui/condition_dialog.h"
#include "presets/preset_condition.h"

using namespace agentic_cmake::gui;
using agentic_cmake::presets::ConditionType;
using agentic_cmake::presets::Json;

namespace {

ConditionDialogContent content_of(const char* text) { return condition_dialog_content(Json::parse(text)); }

}  // namespace

TEST(ConditionDialogContent, EqualsRhsChangedGivesTheSameJsonWithTheNewRhs) {
    auto content = content_of(R"({"type": "equals", "lhs": "${hostSystemName}", "rhs": "Windows"})");
    ASSERT_TRUE(content.form.has_value());
    content.form->rhs = "Linux";
    EXPECT_EQ(condition_from_dialog(*content.form),
              Json::parse(R"({"type": "equals", "lhs": "${hostSystemName}", "rhs": "Linux"})"));
}

TEST(ConditionDialogContent, AllOfGivesOnlyItsReadOnlyJsonText) {
    const Json condition = Json::parse(R"({"type": "allOf", "conditions": [{"type": "const", "value": true}]})");
    const auto content = condition_dialog_content(condition);
    EXPECT_FALSE(content.form.has_value());
    EXPECT_EQ(content.json_text, condition.dump(2));
}

TEST(ConditionDialogContent, NullGivesOnlyItsJsonText) {
    const auto content = content_of("null");
    EXPECT_FALSE(content.form.has_value());
    EXPECT_EQ(content.json_text, "null");
}

TEST(ConditionDialogContent, ListIsOneEntryPerLine) {
    const auto content = content_of(R"({"type": "inList", "string": "x", "list": ["a", "b c"]})");
    ASSERT_TRUE(content.form.has_value());
    EXPECT_EQ(content.form->list_lines, "a\nb c");
}

TEST(ConditionDialogContent, ListLinesGiveTheListWithoutEmptyLines) {
    ConditionDialogValues values;
    values.type = ConditionType::NotInList;
    values.string = "s";
    values.list_lines = "a\n\nb\n";
    EXPECT_EQ(condition_from_dialog(values),
              Json::parse(R"({"type": "notInList", "string": "s", "list": ["a", "b"]})"));
}

TEST(ConditionDialogContent, OkGivesOnlyTheFieldsOfTheChosenType) {
    auto content = content_of(R"({"type": "equals", "lhs": "a", "rhs": "b"})");
    ASSERT_TRUE(content.form.has_value());
    content.form->type = ConditionType::Const;
    content.form->value = true;
    EXPECT_EQ(condition_from_dialog(*content.form), Json::parse(R"({"type": "const", "value": true})"));
}

TEST(ConditionFieldsShown, EqualsAndNotEqualsShowLhsAndRhs) {
    for (const auto type : {ConditionType::Equals, ConditionType::NotEquals}) {
        EXPECT_EQ(condition_fields_shown(type), (ConditionFieldsShown{.lhs = true, .rhs = true}));
    }
}

TEST(ConditionFieldsShown, InListAndNotInListShowStringAndList) {
    for (const auto type : {ConditionType::InList, ConditionType::NotInList}) {
        EXPECT_EQ(condition_fields_shown(type), (ConditionFieldsShown{.string = true, .list = true}));
    }
}

TEST(ConditionFieldsShown, MatchesAndNotMatchesShowStringAndRegex) {
    for (const auto type : {ConditionType::Matches, ConditionType::NotMatches}) {
        EXPECT_EQ(condition_fields_shown(type), (ConditionFieldsShown{.string = true, .regex = true}));
    }
}

TEST(ConditionFieldsShown, ConstShowsValue) {
    EXPECT_EQ(condition_fields_shown(ConditionType::Const), (ConditionFieldsShown{.value = true}));
}
