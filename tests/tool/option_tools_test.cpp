#include <gtest/gtest.h>

#include <expected>
#include <string>

#include "edit_tools_test_helpers.h"
#include "tool/condition_edits.h"
#include "tool/option_edits.h"
#include "tool/option_tools.h"
#include "tool/target_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::tool;
using pending_snapshot::snapshot;

namespace {

// The option tools on the project of option_test_project.h: ENABLE_SAN is editable, LOCKED is not.
class OptionToolsTest : public pending_snapshot::EditToolsTest {
protected:
    // Checks that `result` is refused with the message of the refused `expected`.
    void expect_refused_as(const std::expected<void, std::string>& result, const EditResult& expected) {
        ASSERT_FALSE(expected.has_value());
        expect_refused(result, expected.error());
    }

    OptionTools tools{session};
};

}  // namespace

TEST_F(OptionToolsTest, CreateOptionPushesOneCommandNamedCreateOptionAndTheName) {
    const cmake::OptionCall option{.name = "WITH_DOCS", .help = "Docs", .default_on = true};

    expect_pushed(tools.create_option(option), "Create option WITH_DOCS", create_option(before, option));
}

TEST_F(OptionToolsTest, EditOptionPushesOneCommandNamedEditOptionAndTheEditedName) {
    const cmake::OptionCall option{.name = "USE_SAN", .help = "Sanitizers"};

    expect_pushed(tools.edit_option("ENABLE_SAN", option), "Edit option ENABLE_SAN",
                  edit_option(before, "ENABLE_SAN", option));
}

TEST_F(OptionToolsTest, DeleteOptionPushesOneCommandNamedDeleteOptionAndTheName) {
    expect_pushed(tools.delete_option("ENABLE_SAN"), "Delete option ENABLE_SAN", delete_option(before, "ENABLE_SAN"));
}

TEST_F(OptionToolsTest, ARefusedOptionEditPushesNothingAndGivesTheMessageOfTheEdit) {
    const cmake::OptionCall bad_name{.name = "BAD NAME", .help = ""};
    const cmake::OptionCall locked{.name = "LOCKED", .help = "Other"};

    expect_refused_as(tools.create_option(bad_name), create_option(before, bad_name));
    expect_refused_as(tools.create_option(locked), create_option(before, locked));
    expect_refused_as(tools.edit_option("LOCKED", locked), edit_option(before, "LOCKED", locked));
    expect_refused_as(tools.delete_option("LOCKED"), delete_option(before, "LOCKED"));
    expect_refused_as(tools.delete_option("MISSING"), delete_option(before, "MISSING"));
}

// A1: a condition then an option through the tools, undone twice, give back the project; a refused delete of a
// locked option pushes nothing.
TEST_F(OptionToolsTest, AConditionAndAnOptionAreUndoneByTwoUndos) {
    TargetTools target_tools{session};
    ASSERT_TRUE(target_tools
                    .set_condition("app", SettingCategory::CompileOptions, 2,
                                   {.block = NewBlock{option_test::san()}})
                    .has_value());
    ASSERT_TRUE(tools.create_option({.name = "ENABLE_TESTS", .help = "Tests"}).has_value());
    EXPECT_TRUE(session.pending().project.find_option("ENABLE_TESTS").has_value());

    stack.undo();
    stack.undo();

    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(snapshot(session.pending()), snapshot(before));
    expect_refused_as(tools.delete_option("LOCKED"), delete_option(before, "LOCKED"));
}
