#include "gui/edit_actions.h"

#include <algorithm>
#include <string>

#include <QCoreApplication>

#include "gui/qt_switches_panel.h"
#include "model/qt_switch_state.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

namespace {

// "&Undo" alone without a command, "&Undo <command>" with one.
QString action_text(const char* action, const char* named_action, const std::string& command) {
    if (command.empty()) {
        return QCoreApplication::translate("MainWindow", action);
    }
    return QCoreApplication::translate("MainWindow", named_action).arg(QString::fromStdString(command));
}

}  // namespace

std::array<QtMenuAction, 3> qt_menu_actions(const tool::ProjectTools& tools) {
    const auto state = tools.state();
    const bool read_only = !state.loaded || state.read_only;
    const auto project = tools.project();
    const auto rows = qt_switch_rows(
        model::project_qt_switches(project ? project->project.qt_auto() : model::ProjectQtAuto{}, read_only));
    std::array<QtMenuAction, 3> actions{};
    std::ranges::transform(rows, actions.begin(), [](const QtSwitchRow& row) {
        return QtMenuAction{.which = row.which, .text = row.label, .checked = row.checked, .enabled = row.enabled};
    });
    return actions;
}

std::optional<QString> trigger_qt_action(tool::ProjectTools& tools, model::QtAuto which, bool on) {
    const auto done = tools.set_project_auto(which, on);
    if (done) {
        return std::nullopt;
    }
    return QString::fromStdString(done.error());
}

// The pending edits only add warnings after the ones they had: fewer warnings (an undo, an Apply) add nothing.
QString new_warnings_text(const std::vector<std::string>& shown, const std::vector<std::string>& warnings) {
    QString text;
    for (std::size_t index = shown.size(); index < warnings.size(); ++index) {
        text += QString::fromStdString(warnings[index]) + '\n';
    }
    return text;
}

EditActions edit_actions(const tool::ToolsState& state) {
    const bool editable = state.loaded && !state.read_only;
    return {.undo_text = action_text(QT_TRANSLATE_NOOP("MainWindow", "&Undo"),
                                     QT_TRANSLATE_NOOP("MainWindow", "&Undo %1"), state.undo_text),
            .redo_text = action_text(QT_TRANSLATE_NOOP("MainWindow", "&Redo"),
                                     QT_TRANSLATE_NOOP("MainWindow", "&Redo %1"), state.redo_text),
            .undo_enabled = editable && !state.undo_text.empty(),
            .redo_enabled = editable && !state.redo_text.empty()};
}

}  // namespace agentic_cmake::gui
