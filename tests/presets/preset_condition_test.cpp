#include "presets/preset_condition.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::ConditionType;
using presets::Json;

presets::ConditionForm form_of(const std::string& text) {
    const auto form = presets::condition_form(Json::parse(text));
    EXPECT_TRUE(form.has_value()) << text;
    return form.value_or(presets::ConditionForm{});
}

// Each simple condition gives a form, and the form gives back the same JSON.
class SimpleConditionRoundTrip : public testing::TestWithParam<std::string> {};

} // namespace

TEST_P(SimpleConditionRoundTrip, FormGivesBackTheSameJson) {
    const Json condition = Json::parse(GetParam());
    EXPECT_EQ(presets::condition_json(form_of(GetParam())), condition);
}

INSTANTIATE_TEST_SUITE_P(PresetCondition, SimpleConditionRoundTrip,
                         testing::Values(R"({"type": "equals", "lhs": "${hostSystemName}", "rhs": "Windows"})",
                                         R"({"type": "notEquals", "lhs": "a", "rhs": "b"})",
                                         R"({"type": "inList", "string": "x", "list": ["x", "y"]})",
                                         R"({"type": "notInList", "string": "z", "list": []})",
                                         R"({"type": "matches", "string": "Linux", "regex": "^Lin"})",
                                         R"({"type": "notMatches", "string": "Darwin", "regex": "^Win"})",
                                         R"({"type": "const", "value": true})",
                                         R"({"type": "const", "value": false})"));

TEST(PresetCondition, EqualsGivesItsTypeLhsAndRhs) {
    const auto form = form_of(R"({"type": "equals", "lhs": "${hostSystemName}", "rhs": "Windows"})");
    EXPECT_EQ(form.type, ConditionType::Equals);
    EXPECT_EQ(form.lhs, "${hostSystemName}");
    EXPECT_EQ(form.rhs, "Windows");
}

TEST(PresetCondition, NotEqualsGivesItsType) {
    EXPECT_EQ(form_of(R"({"type": "notEquals", "lhs": "a", "rhs": "b"})").type, ConditionType::NotEquals);
}

TEST(PresetCondition, InListGivesItsStringAndList) {
    const auto form = form_of(R"({"type": "inList", "string": "x", "list": ["x", "y"]})");
    EXPECT_EQ(form.type, ConditionType::InList);
    EXPECT_EQ(form.string, "x");
    EXPECT_EQ(form.list, (std::vector<std::string>{"x", "y"}));
}

TEST(PresetCondition, NotInListGivesItsType) {
    EXPECT_EQ(form_of(R"({"type": "notInList", "string": "x", "list": ["y"]})").type, ConditionType::NotInList);
}

TEST(PresetCondition, MatchesGivesItsStringAndRegex) {
    const auto form = form_of(R"({"type": "matches", "string": "Linux", "regex": "^Lin"})");
    EXPECT_EQ(form.type, ConditionType::Matches);
    EXPECT_EQ(form.string, "Linux");
    EXPECT_EQ(form.regex, "^Lin");
}

TEST(PresetCondition, NotMatchesGivesItsType) {
    EXPECT_EQ(form_of(R"({"type": "notMatches", "string": "a", "regex": "b"})").type, ConditionType::NotMatches);
}

TEST(PresetCondition, ConstGivesItsValue) {
    const auto form = form_of(R"({"type": "const", "value": true})");
    EXPECT_EQ(form.type, ConditionType::Const);
    EXPECT_TRUE(form.value);
}

TEST(PresetCondition, FormGivesOnlyTheFieldsOfItsType) {
    presets::ConditionForm form{.type = ConditionType::Matches, .lhs = "l", .rhs = "r", .string = "s",
                                .list = {"a"}, .regex = "re", .value = true};
    EXPECT_EQ(presets::condition_json(form), Json::parse(R"({"type": "matches", "string": "s", "regex": "re"})"));
}

TEST(PresetCondition, CompoundConditionsGiveNoForm) {
    for (const char* text : {R"({"type": "allOf", "conditions": [{"type": "const", "value": true}]})",
                             R"({"type": "anyOf", "conditions": []})",
                             R"({"type": "not", "condition": {"type": "const", "value": false}})", "null"}) {
        EXPECT_FALSE(presets::condition_form(Json::parse(text)).has_value()) << text;
    }
}

TEST(PresetCondition, SimpleConditionWithAFieldOfTheWrongTypeGivesNoForm) {
    EXPECT_FALSE(presets::condition_form(Json::parse(R"({"type": "equals", "lhs": 1, "rhs": "b"})")).has_value());
    EXPECT_FALSE(presets::condition_form(Json::parse(R"({"type": "inList", "string": "a", "list": [1]})")).has_value());
}

TEST(PresetCondition, SimpleConditionWithAnUnknownKeyGivesNoForm) {
    EXPECT_FALSE(
        presets::condition_form(Json::parse(R"({"type": "const", "value": true, "extra": 1})")).has_value());
}

TEST(PresetCondition, TextIsTheJsonIndentedBy2Spaces) {
    const Json condition = Json::parse(R"({"type": "not", "condition": {"type": "const", "value": false}})");
    EXPECT_EQ(presets::condition_text(condition), condition.dump(2));
    EXPECT_EQ(presets::condition_text(Json(nullptr)), "null");
}
