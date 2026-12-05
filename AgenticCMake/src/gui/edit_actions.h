#pragma once

#include <QString>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::gui {

// The state of Edit > Undo and Edit > Redo.
struct EditActions {
    QString undo_text;
    QString redo_text;
    bool undo_enabled = false;
    bool redo_enabled = false;
};

// Undo and Redo name the next command to undo or redo, and are enabled only when there is one and the project is
// not read-only.
EditActions edit_actions(const tool::CommandStack& stack, bool read_only);

}  // namespace agentic_cmake::gui
