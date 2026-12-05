#include <string>

#include <gtest/gtest.h>

#include "gui/variables_panel.h"
#include "model/variables_model.h"
#include "tool/command.h"  // the CommandStack of the test destroys its commands
#include "tool/command_stack.h"
#include "tool/variable_editing.h"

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

TEST(VariablesPanel, ButtonsAreEnabledOnlyWithPendingValues) {
    VariablesModel model({{.name = "NAME", .type = "STRING", .value = "a"}});
    EXPECT_FALSE(buttons_enabled(model));
    model.set_pending({{.name = "NAME", .value = "b"}});
    EXPECT_TRUE(buttons_enabled(model));
    model.set_pending({});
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

// Headless: the panel is not created; the main window wires its model and its "Cancel" button to a
// VariableEditing, as here.
TEST(VariablesPanel, ButtonsAreDisabledOnceCancelUndidTheEdits) {
    VariablesModel model({{.name = "NAME", .type = "STRING", .value = "a"}});
    agentic_cmake::tool::CommandStack stack;
    agentic_cmake::tool::VariableEditing editing{stack, [](const auto&) {}};
    editing.set_entries({{.name = "NAME", .type = "STRING", .value = "a"}});
    editing.add_listener([&] { model.set_pending(editing.changes()); });
    model.set_edit_function([&](const std::string& name, const std::string& value) {
        ASSERT_TRUE(editing.set_variable(name, value).has_value());
    });
    const auto value = model.index(0, VariablesModel::ValueColumn);
    model.setData(value, QString("b"));
    model.setData(value, QString("c"));
    EXPECT_TRUE(buttons_enabled(model));
    editing.cancel();
    EXPECT_FALSE(buttons_enabled(model));
}
