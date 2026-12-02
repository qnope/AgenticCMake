#include <gtest/gtest.h>

#include "gui/choice_list.h"

using agentic_cmake::gui::choice_items;
using agentic_cmake::gui::ChoiceItem;
using agentic_cmake::gui::click_choice;

namespace {

const std::vector<std::string> BuildTypes{"Debug", "Release", "MinSizeRel"};

}  // namespace

TEST(ChoiceList, OneCheckableItemPerStringWithTheValueChecked) {
    const std::vector<ChoiceItem> expected{{"Debug", false}, {"Release", true}, {"MinSizeRel", false}};
    EXPECT_EQ(choice_items(BuildTypes, "Release"), expected);
}

TEST(ChoiceList, ValueNotAmongTheStringsIsAFirstCheckedItem) {
    const std::vector<ChoiceItem> expected{
        {"Custom", true}, {"Debug", false}, {"Release", false}, {"MinSizeRel", false}};
    EXPECT_EQ(choice_items(BuildTypes, "Custom"), expected);
}

TEST(ChoiceList, ClickingAnItemChecksOnlyItAndGivesItsText) {
    const auto choice = click_choice(choice_items(BuildTypes, "Release"), 0);
    const std::vector<ChoiceItem> expected{{"Debug", true}, {"Release", false}, {"MinSizeRel", false}};
    EXPECT_EQ(choice.items, expected);
    EXPECT_EQ(choice.value, "Debug");
}

TEST(ChoiceList, EmptyValueIsAFirstCheckedItem) {
    const std::vector<ChoiceItem> expected{
        {"", true}, {"Debug", false}, {"Release", false}, {"MinSizeRel", false}};
    EXPECT_EQ(choice_items(BuildTypes, ""), expected);
}
