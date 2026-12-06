#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <QString>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/qt_auto.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::gui {

// The state of Edit > Undo and Edit > Redo.
struct EditActions {
    QString undo_text;
    QString redo_text;
    bool undo_enabled = false;
    bool redo_enabled = false;
};

// Undo and Redo name the next edit of the tools to undo or redo, and are enabled only when there is one and the
// project is loaded and not read-only.
EditActions edit_actions(const tool::ToolsState& state);

// An action of the Qt menu: one checkable project switch.
struct QtMenuAction {
    model::QtAuto which = model::QtAuto::Moc;
    QString text;
    bool checked = false;
    bool enabled = false;
};

// The actions AUTOMOC, AUTOUIC, AUTORCC of the Qt menu, checked as the project switches of the tools; disabled
// when no project is loaded or when it is read-only.
std::array<QtMenuAction, 3> qt_menu_actions(const tool::ProjectTools& tools);

// Turns the project switch of a triggered action; gives the message to show when the tools refuse it.
std::optional<QString> trigger_qt_action(tool::ProjectTools& tools, model::QtAuto which, bool on);

// The text that the Output panel adds for the warnings of the pending edits: those of `warnings` after the ones
// already `shown`, one per line; empty when there is none.
QString new_warnings_text(const std::vector<std::string>& shown, const std::vector<std::string>& warnings);

}  // namespace agentic_cmake::gui
