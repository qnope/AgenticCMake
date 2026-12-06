#include "gui/option_dialog.h"

#include <utility>

#include <QPushButton>

#include "model/project.h"
#include "tool/option_edits.h"

namespace agentic_cmake::gui {

namespace {

std::string trimmed(const std::string& text) { return QString::fromStdString(text).trimmed().toStdString(); }

}  // namespace

cmake::OptionCall option_request(const OptionFields& fields) {
    return {.name = trimmed(fields.name), .help = trimmed(fields.help), .default_on = fields.default_on};
}

OptionFields option_fields(const model::DeclaredOption& option) {
    return {.name = option.name, .help = option.help, .default_on = option.default_on};
}

OptionValidation option_validation(const model::PendingProject& pending, const cmake::OptionCall& request,
                                   const std::optional<std::string>& edited_name) {
    const auto result = edited_name ? tool::edit_option(pending, *edited_name, request)
                                    : tool::create_option(pending, request);
    if (!result) {
        return {.ok_enabled = false, .error = result.error()};
    }
    return {.ok_enabled = true};
}

OptionDialog::OptionDialog(model::PendingProject pending, QWidget* parent)
    : OptionDialog(std::move(pending), std::nullopt, parent) {}

OptionDialog::OptionDialog(model::PendingProject pending, const model::DeclaredOption& option, QWidget* parent)
    : OptionDialog(std::move(pending), option.name, parent) {
    setWindowTitle(tr("Edit option"));
    const auto fields = option_fields(option);
    ui_.name->setText(QString::fromStdString(fields.name));
    ui_.help->setText(QString::fromStdString(fields.help));
    ui_.default_on->setChecked(fields.default_on);
}

OptionDialog::OptionDialog(model::PendingProject pending, std::optional<std::string> edited_name, QWidget* parent)
    : QDialog(parent), pending_(std::move(pending)), edited_name_(std::move(edited_name)) {
    ui_.setupUi(this);
    connect(ui_.name, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.help, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.default_on, &QCheckBox::toggled, this, [this] { validate(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

cmake::OptionCall OptionDialog::request() const {
    return option_request({.name = ui_.name->text().toStdString(),
                           .help = ui_.help->text().toStdString(),
                           .default_on = ui_.default_on->isChecked()});
}

void OptionDialog::validate() {
    const auto validation = option_validation(pending_, request(), edited_name_);
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(validation.ok_enabled);
    ui_.error->setText(QString::fromStdString(validation.error));
}

}  // namespace agentic_cmake::gui
