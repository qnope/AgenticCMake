#include "gui/link_package_dialog.h"

#include <QPushButton>

#include "model/package_guess.h"

namespace agentic_cmake::gui {

namespace {

bool blank(const std::string& text) { return text.find_first_not_of(" \t") == std::string::npos; }

std::string trimmed_text(const QLineEdit& field) { return field.text().trimmed().toStdString(); }

}  // namespace

LinkPackageFields fill_link_package(LinkPackageFields fields) {
    const auto guess = model::guess_package(fields.port);
    if (!fields.find_package_name_edited) {
        fields.find_package_name = guess.find_package_name;
    }
    if (!fields.imported_target_edited) {
        fields.imported_target = guess.imported_target;
    }
    return fields;
}

bool link_package_complete(const LinkPackageFields& fields) {
    return !blank(fields.port) && !blank(fields.find_package_name) && !blank(fields.imported_target);
}

LinkPackageDialog::LinkPackageDialog(QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    connect(ui_.port, &QLineEdit::textChanged, this, [this] { port_typed(); });
    connect(ui_.find_package_name, &QLineEdit::textEdited, this, [this] { find_package_name_edited_ = true; });
    connect(ui_.imported_target, &QLineEdit::textEdited, this, [this] { imported_target_edited_ = true; });
    connect(ui_.find_package_name, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.imported_target, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

LinkPackageFields LinkPackageDialog::fields() const {
    return {.port = trimmed_text(*ui_.port),
            .find_package_name = trimmed_text(*ui_.find_package_name),
            .imported_target = trimmed_text(*ui_.imported_target),
            .find_package_name_edited = find_package_name_edited_,
            .imported_target_edited = imported_target_edited_};
}

void LinkPackageDialog::port_typed() {
    const auto filled = fill_link_package(fields());
    if (!filled.find_package_name_edited) {
        ui_.find_package_name->setText(QString::fromStdString(filled.find_package_name));
    }
    if (!filled.imported_target_edited) {
        ui_.imported_target->setText(QString::fromStdString(filled.imported_target));
    }
    validate();
}

void LinkPackageDialog::validate() {
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(link_package_complete(fields()));
}

}  // namespace agentic_cmake::gui
