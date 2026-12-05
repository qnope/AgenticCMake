#pragma once

#include <optional>
#include <string>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "presets/fwd_decls.h"
#include "presets/preset_condition.h"
#include "ui_condition_dialog.h"

namespace agentic_cmake::gui {

// The values of the widgets of the condition form: the list is one entry per line.
struct ConditionDialogValues {
    presets::ConditionType type = presets::ConditionType::Equals;
    std::string lhs;
    std::string rhs;
    std::string string;
    std::string list_lines;
    std::string regex;
    bool value = false;
};

// What the dialog shows: the form of a simple condition, or else only the
// read-only JSON text of the condition.
struct ConditionDialogContent {
    std::optional<ConditionDialogValues> form;
    std::string json_text;
};

// The fields of the form shown for a type.
struct ConditionFieldsShown {
    bool lhs = false;
    bool rhs = false;
    bool string = false;
    bool list = false;
    bool regex = false;
    bool value = false;

    bool operator==(const ConditionFieldsShown&) const = default;
};

ConditionDialogContent condition_dialog_content(const presets::Json& condition);

ConditionFieldsShown condition_fields_shown(presets::ConditionType type);

// The condition given on OK: the chosen type with its fields only, the empty lines of the list left out.
presets::Json condition_from_dialog(const ConditionDialogValues& values);

// Shows a preset condition: a form for a simple condition, read-only JSON text for the others.
class ConditionDialog : public QDialog {
public:
    explicit ConditionDialog(const presets::Json& condition, QWidget* parent = nullptr);

    // Whether the condition is shown as a form, so OK gives a new condition.
    bool editable() const;

    // The condition of the form, as condition_from_dialog gives it.
    presets::Json condition() const;

private:
    void show_form(const ConditionDialogValues& values);
    void show_fields_of_type();
    ConditionDialogValues values() const;

    Ui::ConditionDialog ui_;
    bool editable_ = false;
};

}  // namespace agentic_cmake::gui
