#include "gui/edit_actions.h"

#include <string>

#include <QCoreApplication>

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
