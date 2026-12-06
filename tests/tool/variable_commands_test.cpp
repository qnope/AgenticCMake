#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "tool/command.h"  // the CommandStack of the test destroys its commands
#include "tool/command_stack.h"
#include "tool/variable_editing.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::configure_command_for_build;
using agentic_cmake::tool::CommandStack;
using agentic_cmake::tool::VariableEditing;

namespace {

using Arguments = std::vector<std::string>;

// A VariableEditing of A (BOOL, OFF) and B (STRING, "old") whose edits go on the stack of the test.
class VariableCommandsTest : public ::testing::Test {
protected:
    VariableCommandsTest() {
        editing.set_entries({CacheEntry{.name = "A", .type = "BOOL", .value = "OFF"},
                             CacheEntry{.name = "B", .type = "STRING", .value = "old"}});
    }

    std::string value(const std::string& name) const {
        const auto& entries = editing.entries();
        return std::ranges::find(entries, name, &CacheEntry::name)->value;
    }

    // Whether the value of the entry is pending.
    bool is_bold(const std::string& name) const {
        return std::ranges::contains(editing.changes(), name, &CacheEntry::name);
    }

    void check_a() { ASSERT_TRUE(editing.set_variable("A", "ON").has_value()); }

    void set_b(const std::string& text) { ASSERT_TRUE(editing.set_variable("B", text).has_value()); }

    CommandStack stack;
    std::vector<Arguments> runs;
    // A fake runner: records the -D arguments cmake would get for each configure.
    VariableEditing editing{stack, [this](const std::vector<CacheEntry>& changes) {
                                auto arguments = configure_command_for_build("build", {}, changes).arguments;
                                arguments.pop_back();  // the build folder
                                runs.push_back(arguments);
                            }};
};

}  // namespace

TEST_F(VariableCommandsTest, SetVariablePushesACommandThatUndoesAndRedoesTheValueAndItsBoldState) {
    set_b("new");
    EXPECT_EQ(stack.undo_text(), "Set B");

    stack.undo();
    EXPECT_EQ(value("B"), "old");
    EXPECT_FALSE(is_bold("B"));
    EXPECT_FALSE(editing.has_changes());

    stack.redo();
    EXPECT_EQ(value("B"), "new");
    EXPECT_TRUE(is_bold("B"));
    EXPECT_TRUE(editing.has_changes());
}

TEST_F(VariableCommandsTest, UndoOfTheSecondEditKeepsTheFirstPending) {
    check_a();
    set_b("new");

    stack.undo();

    EXPECT_EQ(value("B"), "old");
    EXPECT_FALSE(is_bold("B"));
    EXPECT_EQ(value("A"), "ON");
    EXPECT_TRUE(is_bold("A"));
}

TEST_F(VariableCommandsTest, SettingTheSameValueIsRefusedAndPushesNothing) {
    EXPECT_EQ(editing.set_variable("B", "old"), std::unexpected{std::string{"No change"}});

    EXPECT_FALSE(stack.can_undo());
    EXPECT_FALSE(editing.has_changes());
}

TEST_F(VariableCommandsTest, CancelUndoesThePendingEditsWhichStayRedoable) {
    check_a();
    set_b("new");

    editing.cancel();

    EXPECT_EQ(value("A"), "OFF");
    EXPECT_EQ(value("B"), "old");
    EXPECT_FALSE(editing.has_changes());
    EXPECT_FALSE(stack.can_undo());
    stack.redo();
    EXPECT_EQ(value("A"), "ON");
}

TEST_F(VariableCommandsTest, CancelUndoesEveryEditEvenWhenTheValueIsBackToTheOriginal) {
    set_b("new");
    set_b("old");

    editing.cancel();

    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, ConfigureRunsTheChangesAsACommand) {
    check_a();

    editing.configure_variables();

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}}));
    EXPECT_EQ(stack.undo_text(), "Configure");
}

TEST_F(VariableCommandsTest, ConfigureWithoutChangesPushesNothing) {
    editing.configure_variables();

    EXPECT_TRUE(runs.empty());
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, UndoOfConfigureReconfiguresWithTheOldValuesAndMakesTheChangesPendingAgain) {
    check_a();
    set_b("new");
    stack.undo();
    editing.configure_variables();
    editing.set_entries({CacheEntry{.name = "A", .type = "BOOL", .value = "ON"},
                       CacheEntry{.name = "B", .type = "STRING", .value = "old"}});  // the reload

    stack.undo();

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}, {"-DA:BOOL=OFF"}}));
    EXPECT_EQ(value("A"), "ON");
    EXPECT_TRUE(is_bold("A"));
    EXPECT_FALSE(is_bold("B"));
}

TEST_F(VariableCommandsTest, ChangesStayPendingAfterTheReloadOfTheUndoneConfigure) {
    check_a();
    editing.configure_variables();
    stack.undo();

    editing.set_entries({CacheEntry{.name = "A", .type = "BOOL", .value = "OFF"},
                       CacheEntry{.name = "B", .type = "STRING", .value = "old"}});

    EXPECT_EQ(value("A"), "ON");
    EXPECT_TRUE(is_bold("A"));
}

TEST_F(VariableCommandsTest, CancelAfterAnUndoneConfigureUndoesTheEditsBeforeIt) {
    check_a();
    editing.configure_variables();
    stack.undo();

    editing.cancel();

    EXPECT_EQ(value("A"), "OFF");
    EXPECT_FALSE(editing.has_changes());
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, CancelAfterConfigureUndoesNothing) {
    check_a();
    editing.configure_variables();

    editing.cancel();

    EXPECT_EQ(stack.undo_text(), "Configure");
}

TEST_F(VariableCommandsTest, RedoOfConfigureRunsTheChangesAgain) {
    check_a();
    editing.configure_variables();
    stack.undo();

    stack.redo();

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}, {"-DA:BOOL=OFF"}, {"-DA:BOOL=ON"}}));
}
