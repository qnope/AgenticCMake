#include <gtest/gtest.h>

#include "gui/variables_panel.h"

using agentic_cmake::gui::name_column_width;
using agentic_cmake::gui::MinimalNameWidth;
using agentic_cmake::gui::MinimalValueWidth;

TEST(VariablesPanel, NameIsNotElidedWhenTheValueKeepsItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 300, .viewport = 900, .type = 80}), 300);
}

TEST(VariablesPanel, NameShrinksToLeaveTheValueItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 800, .viewport = 900, .type = 80}), 900 - 80 - MinimalValueWidth);
}

TEST(VariablesPanel, NameNeverGoesBelowItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 800, .viewport = 100, .type = 80}), MinimalNameWidth);
}
