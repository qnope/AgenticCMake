#include <gtest/gtest.h>

#include <QString>

#include "gui/edit_actions.h"
#include "model/project.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;

namespace {

// Tools on a project with the editable target app, which write nothing; read-only or not.
struct EditMenuTools {
    explicit EditMenuTools(bool read_only = false) {
        tools.loaded({.kind = tool::LoadKind::Open,
                      .project = model::Project{{model::Directory{.source_path = ".", .targets = {"app"}}},
                                                {model::Target{.name = "app",
                                                               .type = model::TargetType::Executable,
                                                               .directory = 0,
                                                               .definition_file = "CMakeLists.txt",
                                                               .definition_line = 1,
                                                               .editable = true}}},
                      .source_folder = "/dev/MyEngine", .read_only = read_only});
    }

    tool::ProjectTools tools{{}};
};

}  // namespace

TEST(EditMenu, NothingToUndoOrRedoDisablesBoth) {
    const EditMenuTools edit;
    const auto actions = gui::edit_actions(edit.tools.state());
    EXPECT_FALSE(actions.undo_enabled);
    EXPECT_FALSE(actions.redo_enabled);
    EXPECT_EQ(actions.undo_text, QString("&Undo"));
    EXPECT_EQ(actions.redo_text, QString("&Redo"));
}

TEST(EditMenu, UndoNamesTheLastEditOfTheTools) {
    EditMenuTools edit;
    ASSERT_TRUE(edit.tools.create_target({.name = "util", .type = model::TargetType::StaticLibrary}));
    const auto actions = gui::edit_actions(edit.tools.state());
    EXPECT_TRUE(actions.undo_enabled);
    EXPECT_EQ(actions.undo_text, QString("&Undo New target"));
    EXPECT_FALSE(actions.redo_enabled);
}

TEST(EditMenu, RedoNamesTheLastEditUndoneByTheTools) {
    EditMenuTools edit;
    ASSERT_TRUE(edit.tools.create_target({.name = "util", .type = model::TargetType::StaticLibrary}));
    ASSERT_TRUE(edit.tools.delete_target("util"));
    ASSERT_TRUE(edit.tools.undo());
    const auto actions = gui::edit_actions(edit.tools.state());
    EXPECT_EQ(actions.undo_text, QString("&Undo New target"));
    EXPECT_TRUE(actions.redo_enabled);
    EXPECT_EQ(actions.redo_text, QString("&Redo Delete target"));
}

TEST(EditMenu, ReadOnlyDisablesUndoAndRedo) {
    const EditMenuTools edit(true);
    const auto actions = gui::edit_actions(edit.tools.state());
    EXPECT_FALSE(actions.undo_enabled);
    EXPECT_FALSE(actions.redo_enabled);
}

TEST(EditMenu, ReadOnlyStateWithUndoTextDisablesUndoAndRedo) {
    const auto actions =
        gui::edit_actions(tool::ToolsState{.loaded = true, .read_only = true, .undo_text = "A", .redo_text = "B"});
    EXPECT_FALSE(actions.undo_enabled);
    EXPECT_FALSE(actions.redo_enabled);
}
