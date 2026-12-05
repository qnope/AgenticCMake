#pragma once

#include <cstddef>
#include <string>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "model/project_edits.h"
#include "model/target_structure_edits.h"
#include "ui_new_target_dialog.h"

namespace agentic_cmake::gui {

// The fields of the new target dialog: the name, the index of the type in the list of the six types (executable,
// static, shared, module, object and interface library), and the new subdirectory, when that location is chosen.
struct NewTargetFields {
    std::string name{};
    int type_index = 0;
    bool new_subdirectory = false;
    std::string subdirectory{};
};

// Whether OK may be pressed, and the error message shown under the fields when it may not.
struct NewTargetValidation {
    bool ok_enabled = false;
    std::string error{};
};

// The request the fields make, to create the target in the directory at index `directory` of the project or in a
// new subdirectory of it.
model::NewTarget new_target_request(const NewTargetFields& fields, std::size_t directory);

// OK is enabled when create_target accepts the request; otherwise the error is its refusal.
NewTargetValidation new_target_validation(const model::PendingProject& pending, const model::NewTarget& request);

// Asks for the name, the type and the location of a target to create in a directory of the pending project.
class NewTargetDialog : public QDialog {
public:
    NewTargetDialog(model::PendingProject pending, std::size_t directory, QWidget* parent = nullptr);

    // The request of the fields, the name and the subdirectory without their surrounding spaces.
    model::NewTarget request() const;

private:
    void validate();

    Ui::NewTargetDialog ui_;
    model::PendingProject pending_;
    std::size_t directory_;
};

}  // namespace agentic_cmake::gui
