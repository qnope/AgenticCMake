#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QString>

#include "gui/edit_actions.h"
#include "model/project.h"
#include "model/qt_auto.h"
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

namespace {

// Tools on a project whose app has no AUTO* switch; its AUTOMOC comes from qt_standard_project_setup().
struct QtMenuTools {
    explicit QtMenuTools(bool read_only = false) {
        tools.loaded(
            {.kind = tool::LoadKind::Open,
             .project = model::Project{{model::Directory{.source_path = ".", .targets = {"app"}}},
                                       {model::Target{.name = "app",
                                                      .type = model::TargetType::Executable,
                                                      .directory = 0,
                                                      .definition_file = "CMakeLists.txt",
                                                      .definition_line = 3,
                                                      .editable = true}},
                                       {},
                                       {},
                                       model::ProjectQtAuto{.moc = {.on = true,
                                                                    .source = model::ProjectAutoSource::StandardProjectSetup}}},
             .source_folder = "/dev/QtApp", .read_only = read_only});
    }

    tool::ProjectTools tools{{}};
};

}  // namespace

TEST(QtMenu, ActionsAreCheckedAsTheProjectSwitches) {
    const QtMenuTools qt;
    const auto actions = gui::qt_menu_actions(qt.tools);

    EXPECT_EQ(actions[0].which, model::QtAuto::Moc);
    EXPECT_EQ(actions[0].text, QString("AUTOMOC"));
    EXPECT_TRUE(actions[0].checked);
    EXPECT_EQ(actions[1].which, model::QtAuto::Uic);
    EXPECT_EQ(actions[1].text, QString("AUTOUIC"));
    EXPECT_FALSE(actions[1].checked);
    EXPECT_EQ(actions[2].which, model::QtAuto::Rcc);
    EXPECT_EQ(actions[2].text, QString("AUTORCC"));
    EXPECT_FALSE(actions[2].checked);
    for (const auto& action : actions) {
        EXPECT_TRUE(action.enabled);
    }
}

TEST(QtMenu, ReadOnlyDisablesEveryAction) {
    const QtMenuTools qt(true);
    const auto actions = gui::qt_menu_actions(qt.tools);

    EXPECT_TRUE(actions[0].checked);
    for (const auto& action : actions) {
        EXPECT_FALSE(action.enabled);
    }
}

TEST(QtMenu, NoProjectDisablesAndUnchecksEveryAction) {
    const tool::ProjectTools tools{{}};
    for (const auto& action : gui::qt_menu_actions(tools)) {
        EXPECT_FALSE(action.enabled);
        EXPECT_FALSE(action.checked);
    }
}

TEST(QtMenu, TriggeringAnActionTurnsTheProjectSwitch) {
    QtMenuTools qt;

    EXPECT_FALSE(gui::trigger_qt_action(qt.tools, model::QtAuto::Uic, true).has_value());

    EXPECT_TRUE(qt.tools.project().value().project.qt_auto().uic.on);
    EXPECT_TRUE(gui::qt_menu_actions(qt.tools)[1].checked);
}

TEST(QtMenu, RefusedTriggerGivesItsMessage) {
    QtMenuTools qt;

    const auto message = gui::trigger_qt_action(qt.tools, model::QtAuto::Moc, false);

    ASSERT_TRUE(message.has_value());
    EXPECT_FALSE(message->isEmpty());
    EXPECT_TRUE(qt.tools.project().value().project.qt_auto().moc.on);
}

TEST(QtWarnings, NewWarningsGiveTheirOutputText) {
    const std::vector<std::string> shown{"AUTORCC was OFF on lib: it is now ON"};
    const std::vector<std::string> now{"AUTORCC was OFF on lib: it is now ON", "AUTOUIC was OFF on app: it is now ON"};

    EXPECT_EQ(gui::new_warnings_text(shown, now), QString("AUTOUIC was OFF on app: it is now ON\n"));
}

TEST(QtWarnings, NoNewWarningGivesNoText) {
    const std::vector<std::string> shown{"AUTOUIC was OFF on app: it is now ON"};

    EXPECT_EQ(gui::new_warnings_text(shown, shown), QString());
    EXPECT_EQ(gui::new_warnings_text(shown, {}), QString());
}

TEST(QtWarnings, AddingAFormToATargetWithoutAutouicGivesTheWarningText) {
    QtMenuTools qt;

    ASSERT_TRUE(qt.tools.add_source("app", "form.ui").has_value());

    EXPECT_EQ(gui::new_warnings_text({}, qt.tools.project().value().warnings),
              QString("AUTOUIC was OFF on app: it is now ON\n"));
}
