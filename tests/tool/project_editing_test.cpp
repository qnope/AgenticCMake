#include <memory>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "model/project.h"
#include "tool/command.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_editing.h"
#include "tool/target_structure_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// A command that does nothing, to fill the stack.
class EmptyCommand : public Command {
public:
    void redo() override {}
    void undo() override {}
    std::string text() const override { return "Empty"; }
};

Project project_with(std::string name) {
    return Project{{Directory{.source_path = ".", .targets = {name}}},
                   {Target{.name = std::move(name), .type = TargetType::Executable, .editable = true}}};
}

EditSession::Edit add_target(std::string name) {
    return [name = std::move(name)](const PendingProject& pending) {
        return create_target(pending, {.name = name, .type = TargetType::StaticLibrary});
    };
}

}  // namespace

TEST(ProjectEditing, OpenClearsTheStackAndStartsASessionOnTheProject) {
    ProjectEditing editing;
    editing.stack().push(std::make_unique<EmptyCommand>());

    EXPECT_TRUE(editing.loaded(LoadKind::Open, project_with("app"), "/dev/MyEngine", false));

    EXPECT_FALSE(editing.stack().can_undo());
    ASSERT_NE(editing.session(), nullptr);
    EXPECT_TRUE(editing.session()->pending().project.find_target("app"));
    EXPECT_EQ(editing.session()->pending().source_folder, "/dev/MyEngine");
    EXPECT_FALSE(editing.session()->has_pending_edits());
}

TEST(ProjectEditing, OpenOfAnotherProjectDropsTheEditsOfTheFirst) {
    ProjectEditing editing;
    editing.loaded(LoadKind::Open, project_with("app"), "/dev/MyEngine", false);
    ASSERT_TRUE(editing.session()->push_edit("New target", add_target("lib")));

    editing.loaded(LoadKind::Open, project_with("tool"), "/dev/Other", false);

    EXPECT_FALSE(editing.stack().can_undo());
    EXPECT_FALSE(editing.session()->has_pending_edits());
    EXPECT_FALSE(editing.session()->pending().project.find_target("lib"));
}

TEST(ProjectEditing, ReadOnlyOpenClearsTheStackAndHasNoSession) {
    ProjectEditing editing;
    editing.loaded(LoadKind::Open, project_with("app"), "/dev/MyEngine", false);
    editing.stack().push(std::make_unique<EmptyCommand>());

    EXPECT_FALSE(editing.loaded(LoadKind::Open, project_with("app"), "", true));

    EXPECT_FALSE(editing.stack().can_undo());
    EXPECT_EQ(editing.session(), nullptr);
}

TEST(ProjectEditing, ReconfigureKeepsTheStackAndShowsTheReloadedProject) {
    ProjectEditing editing;
    editing.loaded(LoadKind::Open, project_with("app"), "/dev/MyEngine", false);
    auto* session = editing.session();
    editing.stack().push(std::make_unique<EmptyCommand>());
    int changes = 0;
    session->add_listener([&] { ++changes; });

    EXPECT_FALSE(editing.loaded(LoadKind::Reconfigure, project_with("reloaded"), "/dev/MyEngine", false));

    EXPECT_TRUE(editing.stack().can_undo());
    EXPECT_EQ(editing.session(), session);
    EXPECT_TRUE(session->pending().project.find_target("reloaded"));
    EXPECT_TRUE(session->loaded().find_target("reloaded"));
    EXPECT_EQ(changes, 1);
}

TEST(ProjectEditing, ReconfigureKeepsThePendingEdits) {
    ProjectEditing editing;
    editing.loaded(LoadKind::Open, project_with("app"), "/dev/MyEngine", false);
    ASSERT_TRUE(editing.session()->push_edit("New target", add_target("lib")));

    editing.loaded(LoadKind::Reconfigure, project_with("reloaded"), "/dev/MyEngine", false);

    EXPECT_TRUE(editing.session()->has_pending_edits());
    EXPECT_TRUE(editing.session()->pending().project.find_target("lib"));
    EXPECT_TRUE(editing.stack().can_undo());
}

TEST(ProjectEditing, ReconfigureWithoutSessionStartsOne) {
    ProjectEditing editing;
    EXPECT_TRUE(editing.loaded(LoadKind::Reconfigure, project_with("app"), "/dev/MyEngine", false));
    ASSERT_NE(editing.session(), nullptr);
}
