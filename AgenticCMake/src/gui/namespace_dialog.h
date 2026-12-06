#pragma once

#include <string>
#include <string_view>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "ui_namespace_dialog.h"

namespace agentic_cmake::gui {

// The state of the namespace dialog: the text of its field, the namespace it gives (the text without its
// surrounding spaces), whether OK may be pressed, and the error message shown under the field when it may not.
struct NamespaceDialogState {
    std::string field_text{};
    std::string ns{};
    bool ok_enabled = false;
    std::string error{};
};

// The state for the text typed in the field: OK is enabled when the namespace passes the segment rule of an
// alias name; otherwise the error is its refusal.
NamespaceDialogState namespace_state(std::string_view typed);

// The state of the dialog when it opens: the field pre-filled with the project name.
NamespaceDialogState initial_namespace_state(std::string_view project_name);

// Asks for the namespace in which every library of the project gets an alias.
class NamespaceDialog : public QDialog {
public:
    explicit NamespaceDialog(std::string_view project_name, QWidget* parent = nullptr);

    // The namespace typed, without its surrounding spaces.
    std::string ns() const;

private:
    void show_state(const NamespaceDialogState& state);

    Ui::NamespaceDialog ui_;
};

}  // namespace agentic_cmake::gui
