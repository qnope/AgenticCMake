#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"
#include "tool/target_structure_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue unlocked(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 2}};
}

SettingValue locked(std::string value, Visibility visibility) {
    return {.value = std::move(value),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 3, .lock = CallLock::Written}};
}

// `app` links `PRIVATE core` (unlocked) and has a locked definition `${DEFS}`.
PendingProject sample_pending() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.links = {unlocked("core", Visibility::Private)};
    app.declared.compile_definitions = {locked("${DEFS}", Visibility::Private)};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .editable = true};
    return {.project = Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, core}}};
}

std::vector<std::string> names(const PendingProject& pending) {
    std::vector<std::string> result;
    for (const auto& target : pending.project.targets()) {
        result.push_back(target.name);
    }
    return result;
}

TargetSettings declared(const PendingProject& pending, std::string_view target) {
    return pending.project.find_target(target).value_or(Target{}).declared;
}

EditSession::Edit add_definition(std::string value) {
    return [value = std::move(value)](const PendingProject& pending) {
        return add_value(pending, "app", SettingCategory::CompileDefinitions, value, Visibility::Private);
    };
}

EditSession::Edit rename_core(std::string new_name) {
    return [new_name = std::move(new_name)](const PendingProject& pending) {
        return rename_target(pending, "core", new_name);
    };
}

class EditCommandsTest : public ::testing::Test {
protected:
    CommandStack stack;
    EditSession session{stack, sample_pending()};
};

}  // namespace

TEST_F(EditCommandsTest, PushingAnEditAppliesItToThePendingProjectAndMarksTheTargetChanged) {
    const auto pushed = session.push_edit("Rename core", rename_core("base"));

    ASSERT_TRUE(pushed.has_value()) << pushed.error();
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "base"}));
    EXPECT_EQ(declared(session.pending(), "app").links.front().value, "base");
    EXPECT_TRUE(session.pending().changed_targets.contains("base"));
    EXPECT_TRUE(session.has_pending_edits());
    EXPECT_EQ(stack.undo_text(), "Rename core");
}

TEST_F(EditCommandsTest, UndoGivesBackThePendingProjectExactlyAsBeforeTheEdit) {
    ASSERT_TRUE(session.push_edit("Add APP", add_definition("APP")).has_value());
    const auto before = session.pending();

    ASSERT_TRUE(session.push_edit("Rename core", rename_core("base")).has_value());
    stack.undo();

    EXPECT_EQ(names(session.pending()), names(before));
    EXPECT_EQ(declared(session.pending(), "app"), declared(before, "app"));
    EXPECT_EQ(declared(session.pending(), "core"), declared(before, "core"));
    EXPECT_EQ(session.pending().changed_targets, before.changed_targets);
    EXPECT_TRUE(session.has_pending_edits());

    stack.undo();
    EXPECT_EQ(declared(session.pending(), "app"), declared(sample_pending(), "app"));
    EXPECT_TRUE(session.pending().changed_targets.empty());
    EXPECT_FALSE(session.has_pending_edits());
}

TEST_F(EditCommandsTest, RedoAppliesTheEditAgain) {
    ASSERT_TRUE(session.push_edit("Rename core", rename_core("base")).has_value());
    stack.undo();

    stack.redo();

    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "base"}));
    EXPECT_TRUE(session.pending().changed_targets.contains("base"));
}

TEST_F(EditCommandsTest, ARefusedEditPushesNothingAndGivesItsMessage) {
    const auto pushed = session.push_edit("Rename core", rename_core("bad name"));

    ASSERT_FALSE(pushed.has_value());
    EXPECT_FALSE(pushed.error().empty());
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "core"}));
    EXPECT_FALSE(session.has_pending_edits());
}

TEST_F(EditCommandsTest, TheEditOfALockedValueIsRefused) {
    const auto pushed = session.push_edit("Remove ${DEFS}", [](const PendingProject& pending) {
        return remove_value(pending, "app", SettingCategory::CompileDefinitions, 0);
    });

    EXPECT_FALSE(pushed.has_value());
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(EditCommandsTest, CancelUndoesThePendingEditsWhichStayOnTheRedoSide) {
    ASSERT_TRUE(session.push_edit("Add APP", add_definition("APP")).has_value());
    ASSERT_TRUE(session.push_edit("Rename core", rename_core("base")).has_value());

    session.cancel();

    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "core"}));
    EXPECT_EQ(declared(session.pending(), "app"), declared(sample_pending(), "app"));
    EXPECT_FALSE(session.has_pending_edits());

    stack.redo();
    stack.redo();
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "base"}));
    EXPECT_EQ(declared(session.pending(), "app").compile_definitions.size(), 2U);
}

TEST_F(EditCommandsTest, EachChangeOfThePendingProjectNotifiesTheListeners) {
    int notified = 0;
    session.add_listener([&] { ++notified; });

    ASSERT_TRUE(session.push_edit("Rename core", rename_core("base")).has_value());
    stack.undo();
    stack.redo();
    EXPECT_FALSE(session.push_edit("Rename core", rename_core("")).has_value());

    EXPECT_EQ(notified, 3);
}

// A listener that adds a listener while it is notified (as the Target panel does when it shows a new target)
// grows the list under the notification: the notification stays valid and the new listener hears the next change.
TEST_F(EditCommandsTest, AListenerAddingAListenerDuringTheNotificationIsSafe) {
    int added_notified = 0;
    bool added = false;
    session.add_listener([&] {
        if (!added) {
            added = true;
            for (int count = 0; count < 8; ++count) {
                session.add_listener([&] { ++added_notified; });
            }
        }
    });
    int second_notifications = 0;
    session.add_listener([&second_notifications] { ++second_notifications; });

    ASSERT_TRUE(session.push_edit("Rename core", rename_core("base")).has_value());
    stack.undo();

    EXPECT_EQ(second_notifications, 2);
    EXPECT_EQ(added_notified, 8);
}

// The views of a session leave it while it still lives, when it is destroyed.
TEST(EditSessionEnd, DestroyingTheSessionNotifiesItsEndListenersWhileItStillLives) {
    CommandStack stack;
    auto session = std::make_unique<EditSession>(stack, sample_pending());
    std::vector<std::string> seen;
    session->add_end_listener([&, shown = session.get()] { seen = names(shown->pending()); });
    ASSERT_TRUE(session->push_edit("Rename core", rename_core("base")).has_value());
    stack.clear();
    EXPECT_TRUE(seen.empty());

    session.reset();

    EXPECT_EQ(seen, (std::vector<std::string>{"app", "base"}));
}
