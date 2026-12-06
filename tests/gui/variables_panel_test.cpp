#include <string>

#include <gtest/gtest.h>

#include "gui/variables_panel.h"
#include "model/variables_model.h"
#include "model/project.h"
#include "tool/project_tools.h"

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

namespace {

// Headless: the panel is not created; the main window wires its model and its buttons to the tools, as here.
struct VariablesOnToolsTest : testing::Test {
    VariablesOnToolsTest() {
        tools.loaded({.kind = agentic_cmake::tool::LoadKind::Open,
                      .project = agentic_cmake::model::Project{{agentic_cmake::model::Directory{}}, {}},
                      .source_folder = "/demo",
                      .cache_entries = {{.name = "NAME", .type = "STRING", .value = "a"}}});
        model.set_edit_function(agentic_cmake::gui::variable_edit(tools));
        tools.add_variables_listener([this] { model.set_pending(agentic_cmake::gui::pending_values(tools)); });
    }

    void edit(const QString& value) { model.setData(model.index(0, VariablesModel::ValueColumn), value); }

    agentic_cmake::tool::ProjectTools tools{{}};
    VariablesModel model{{{.name = "NAME", .type = "STRING", .value = "a"}}};
};

}  // namespace

TEST_F(VariablesOnToolsTest, ACellEditBecomesAPendingValueOfTheTools) {
    edit("b");

    const auto variables = tools.variables().value();
    ASSERT_EQ(variables.size(), 1U);
    EXPECT_TRUE(variables[0].pending);
    EXPECT_EQ(variables[0].entry.value, "b");
    EXPECT_EQ(tools.state().undo_text, "Set NAME");
    EXPECT_TRUE(buttons_enabled(model));
}

TEST_F(VariablesOnToolsTest, PendingValuesAreTheEntriesWithAPendingValue) {
    EXPECT_TRUE(agentic_cmake::gui::pending_values(tools).empty());

    edit("b");

    const auto pending = agentic_cmake::gui::pending_values(tools);
    ASSERT_EQ(pending.size(), 1U);
    EXPECT_EQ(pending[0].name, "NAME");
    EXPECT_EQ(pending[0].value, "b");
}

TEST_F(VariablesOnToolsTest, ButtonsAreDisabledOnceCancelUndidTheEdits) {
    edit("b");
    edit("c");
    EXPECT_TRUE(buttons_enabled(model));

    ASSERT_TRUE(tools.cancel_variables().has_value());

    EXPECT_FALSE(buttons_enabled(model));
    EXPECT_EQ(tools.state().undo_text, "");
}
