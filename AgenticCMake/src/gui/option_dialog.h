#pragma once

#include <optional>
#include <string>

#include <QDialog>

#include "cmake/option_edit.h"
#include "gui/fwd_decls.h"
#include "model/pending_project.h"
#include "ui_option_dialog.h"

namespace agentic_cmake::gui {

// The fields of the option dialog: the name, the help and the default check box.
struct OptionFields {
    std::string name{};
    std::string help{};
    bool default_on = false;
};

// Whether OK may be pressed, and the error message shown under the fields when it may not.
struct OptionValidation {
    bool ok_enabled = false;
    std::string error{};
};

// The request the fields make, the name and the help without their surrounding spaces.
cmake::OptionCall option_request(const OptionFields& fields);

// The fields of the dialog in edit mode, filled with the declared `option`.
OptionFields option_fields(const model::DeclaredOption& option);

// OK is enabled when create_option (B16) accepts the request, or edit_option (B17) of the declared option
// `edited_name` in edit mode; otherwise the error is their refusal.
OptionValidation option_validation(const model::PendingProject& pending, const cmake::OptionCall& request,
                                   const std::optional<std::string>& edited_name = std::nullopt);

// Asks for the name, the help and the default of an option to create, or of a declared option to edit.
class OptionDialog : public QDialog {
public:
    // Creation mode: the fields are empty.
    explicit OptionDialog(model::PendingProject pending, QWidget* parent = nullptr);
    // Edit mode: the fields are filled with `option`.
    OptionDialog(model::PendingProject pending, const model::DeclaredOption& option, QWidget* parent = nullptr);

    cmake::OptionCall request() const;

private:
    OptionDialog(model::PendingProject pending, std::optional<std::string> edited_name, QWidget* parent);
    void validate();

    Ui::OptionDialog ui_;
    model::PendingProject pending_;
    std::optional<std::string> edited_name_;
};

}  // namespace agentic_cmake::gui
