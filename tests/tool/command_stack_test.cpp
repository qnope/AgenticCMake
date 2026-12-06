#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "tool/command.h"
#include "tool/command_stack.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

using Log = std::vector<std::string>;

// A command that records each call of redo and undo in a shared log, as "redo <text>" or "undo <text>".
class RecordingCommand : public Command {
public:
    RecordingCommand(std::string text, std::shared_ptr<Log> log) : text_(std::move(text)), log_(std::move(log)) {}

    void redo() override { log_->push_back("redo " + text_); }
    void undo() override { log_->push_back("undo " + text_); }
    std::string text() const override { return text_; }

private:
    std::string text_;
    std::shared_ptr<Log> log_;
};

class CommandStackTest : public ::testing::Test {
protected:
    void push(const std::string& text) { stack.push(std::make_unique<RecordingCommand>(text, log)); }

    std::shared_ptr<Log> log = std::make_shared<Log>();
    CommandStack stack;
};

}  // namespace

TEST_F(CommandStackTest, PushRunsRedoOnceAndMakesTheCommandTheNextUndo) {
    push("first");

    EXPECT_EQ(*log, (Log{"redo first"}));
    EXPECT_TRUE(stack.can_undo());
    EXPECT_EQ(stack.undo_text(), "first");
}

TEST_F(CommandStackTest, UndoThenRedoCallUndoThenRedoOfTheLastCommand) {
    push("first");
    push("second");

    stack.undo();
    stack.redo();

    EXPECT_EQ(*log, (Log{"redo first", "redo second", "undo second", "redo second"}));
}

TEST_F(CommandStackTest, UndoAndRedoWithNothingToDoCallNothing) {
    stack.undo();
    stack.redo();
    push("first");
    stack.redo();
    stack.undo();
    stack.undo();

    EXPECT_EQ(*log, (Log{"redo first", "undo first"}));
}

TEST_F(CommandStackTest, PushAfterUndoDropsTheUndoneCommands) {
    push("first");
    push("second");
    stack.undo();

    push("third");

    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "third");
    stack.undo();
    EXPECT_EQ(stack.undo_text(), "first");
    EXPECT_EQ(stack.redo_text(), "third");
}

TEST_F(CommandStackTest, StateFollowsEachStep) {
    EXPECT_FALSE(stack.can_undo());
    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "");
    EXPECT_EQ(stack.redo_text(), "");

    push("first");
    EXPECT_TRUE(stack.can_undo());
    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "first");
    EXPECT_EQ(stack.redo_text(), "");

    stack.undo();
    EXPECT_FALSE(stack.can_undo());
    EXPECT_TRUE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "");
    EXPECT_EQ(stack.redo_text(), "first");

    stack.redo();
    EXPECT_TRUE(stack.can_undo());
    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "first");
    EXPECT_EQ(stack.redo_text(), "");
}

TEST_F(CommandStackTest, ClearEmptiesTheStack) {
    push("first");
    push("second");
    stack.undo();

    stack.clear();

    EXPECT_FALSE(stack.can_undo());
    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "");
    EXPECT_EQ(stack.redo_text(), "");
    stack.undo();
    stack.redo();
    EXPECT_EQ(*log, (Log{"redo first", "redo second", "undo second"}));
}

TEST_F(CommandStackTest, ListenerIsNotifiedOncePerChange) {
    int notifications = 0;
    stack.add_listener([&notifications] { ++notifications; });

    push("first");
    EXPECT_EQ(notifications, 1);
    stack.undo();
    EXPECT_EQ(notifications, 2);
    stack.redo();
    EXPECT_EQ(notifications, 3);
    stack.clear();
    EXPECT_EQ(notifications, 4);
}

TEST_F(CommandStackTest, ListenerIsNotNotifiedWhenNothingChanges) {
    int notifications = 0;
    stack.add_listener([&notifications] { ++notifications; });

    stack.undo();
    stack.redo();
    stack.clear();

    EXPECT_EQ(notifications, 0);
}

TEST_F(CommandStackTest, EveryListenerIsNotified) {
    int first_notifications = 0;
    int second_notifications = 0;
    stack.add_listener([&first_notifications] { ++first_notifications; });
    stack.add_listener([&second_notifications] { ++second_notifications; });

    push("first");

    EXPECT_EQ(first_notifications, 1);
    EXPECT_EQ(second_notifications, 1);
}

// A1: push three commands, undo twice, redo once, then push a fourth.
TEST_F(CommandStackTest, ThreePushesTwoUndosOneRedoThenAFourthPush) {
    push("first");
    push("second");
    push("third");
    stack.undo();
    stack.undo();
    stack.redo();

    EXPECT_EQ(*log, (Log{"redo first", "redo second", "redo third", "undo third", "undo second", "redo second"}));
    EXPECT_EQ(stack.undo_text(), "second");
    EXPECT_EQ(stack.redo_text(), "third");

    push("fourth");

    EXPECT_FALSE(stack.can_redo());
    EXPECT_EQ(stack.undo_text(), "fourth");
}

// The Edit menu and the panels may add listeners while they are notified.
TEST_F(CommandStackTest, AListenerAddingAListenerDuringTheNotificationIsSafe) {
    int added_notifications = 0;
    bool added = false;
    stack.add_listener([&] {
        if (!added) {
            added = true;
            for (int count = 0; count < 8; ++count) {
                stack.add_listener([&added_notifications] { ++added_notifications; });
            }
        }
    });
    int second_notifications = 0;
    stack.add_listener([&second_notifications] { ++second_notifications; });

    push("first");
    stack.undo();

    EXPECT_EQ(second_notifications, 2);
    EXPECT_EQ(added_notifications, 8);
}
