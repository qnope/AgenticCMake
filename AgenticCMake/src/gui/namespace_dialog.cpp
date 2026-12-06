#include "gui/namespace_dialog.h"

#include <QPushButton>

#include "tool/alias_name.h"

namespace agentic_cmake::gui {

namespace {

std::string trimmed(std::string_view text) {
    constexpr std::string_view Blanks = " \t";
    const auto first = text.find_first_not_of(Blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string{text.substr(first, text.find_last_not_of(Blanks) - first + 1)};
}

}  // namespace

NamespaceDialogState namespace_state(std::string_view typed) {
    NamespaceDialogState state{.field_text = std::string{typed}, .ns = trimmed(typed)};
    const auto checked = tool::check_alias_segments(state.ns);
    state.ok_enabled = checked.has_value();
    if (!checked) {
        state.error = checked.error();
    }
    return state;
}

NamespaceDialogState initial_namespace_state(std::string_view project_name) { return namespace_state(project_name); }

NamespaceDialog::NamespaceDialog(std::string_view project_name, QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    const auto initial = initial_namespace_state(project_name);
    ui_.ns->setText(QString::fromStdString(initial.field_text));
    show_state(initial);
    connect(ui_.ns, &QLineEdit::textChanged, this,
            [this](const QString& text) { show_state(namespace_state(text.toStdString())); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

std::string NamespaceDialog::ns() const { return namespace_state(ui_.ns->text().toStdString()).ns; }

void NamespaceDialog::show_state(const NamespaceDialogState& state) {
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(state.ok_enabled);
    ui_.error->setText(QString::fromStdString(state.error));
}

}  // namespace agentic_cmake::gui
