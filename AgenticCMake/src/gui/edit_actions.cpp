#include "gui/edit_actions.h"

#include <string>

#include <QCoreApplication>

#include "model/command_stack.h"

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

EditActions edit_actions(const model::CommandStack& stack, bool read_only) {
    return {.undo_text = action_text(QT_TRANSLATE_NOOP("MainWindow", "&Undo"),
                                     QT_TRANSLATE_NOOP("MainWindow", "&Undo %1"), stack.undo_text()),
            .redo_text = action_text(QT_TRANSLATE_NOOP("MainWindow", "&Redo"),
                                     QT_TRANSLATE_NOOP("MainWindow", "&Redo %1"), stack.redo_text()),
            .undo_enabled = !read_only && stack.can_undo(),
            .redo_enabled = !read_only && stack.can_redo()};
}

}  // namespace agentic_cmake::gui
