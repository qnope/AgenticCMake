#include <gtest/gtest.h>

#include "gui/variables_panel.h"
#include "model/variables_model.h"

using agentic_cmake::gui::buttons_enabled;
using agentic_cmake::gui::buttons_visible;
using agentic_cmake::gui::name_column_width;
using agentic_cmake::gui::MinimalNameWidth;
using agentic_cmake::gui::MinimalValueWidth;
using agentic_cmake::model::VariablesModel;

TEST(VariablesPanel, NameIsNotElidedWhenTheValueKeepsItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 300, .viewport = 900, .type = 80}), 300);
}

TEST(VariablesPanel, NameShrinksToLeaveTheValueItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 800, .viewport = 900, .type = 80}), 900 - 80 - MinimalValueWidth);
}

TEST(VariablesPanel, NameNeverGoesBelowItsMinimalWidth) {
    EXPECT_EQ(name_column_width({.contents = 800, .viewport = 100, .type = 80}), MinimalNameWidth);
}

TEST(VariablesPanel, ButtonsAreEnabledOnlyWithPendingChanges) {
    VariablesModel model({{.name = "NAME", .type = "STRING", .value = "a"}});
    const auto value = model.index(0, VariablesModel::ValueColumn);
    EXPECT_FALSE(buttons_enabled(model));
    model.setData(value, QString("b"));
    EXPECT_TRUE(buttons_enabled(model));
    model.discard_changes();
    EXPECT_FALSE(buttons_enabled(model));
}

// Headless: the panel is not created; it hides its buttons when buttons_visible() is false.
TEST(VariablesPanel, ButtonsAreHiddenWhileTheModelIsReadOnly) {
    VariablesModel model({{.name = "NAME", .type = "STRING", .value = "a"}});
    EXPECT_TRUE(buttons_visible(model));
    model.set_read_only(true);
    EXPECT_FALSE(buttons_visible(model));
    model.set_read_only(false);
    EXPECT_TRUE(buttons_visible(model));
}

// Headless: the panel is not created; its "Cancel" button calls cancel() of the model.
TEST(VariablesPanel, ButtonsAreDisabledOnceCancelUndidTheEdits) {
    VariablesModel model({{.name = "NAME", .type = "STRING", .value = "a"}});
    const auto value = model.index(0, VariablesModel::ValueColumn);
    model.setData(value, QString("b"));
    model.setData(value, QString("c"));
    model.cancel();
    EXPECT_FALSE(buttons_enabled(model));
}
