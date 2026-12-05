#include "gui/new_target_dialog.h"

#include <array>
#include <utility>

#include <QPushButton>

#include "model/project.h"

namespace agentic_cmake::gui {

namespace {

// The types of the type list of the dialog, in its order.
constexpr std::array NewTargetTypes{
    model::TargetType::Executable,    model::TargetType::StaticLibrary, model::TargetType::SharedLibrary,
    model::TargetType::ModuleLibrary, model::TargetType::ObjectLibrary, model::TargetType::InterfaceLibrary,
};

std::string trimmed_text(const QLineEdit& field) { return field.text().trimmed().toStdString(); }

}  // namespace

model::NewTarget new_target_request(const NewTargetFields& fields, std::size_t directory) {
    model::NewTarget request{.name = fields.name,
                             .type = NewTargetTypes.at(static_cast<std::size_t>(fields.type_index)),
                             .directory = directory};
    if (fields.new_subdirectory) {
        request.subdirectory = fields.subdirectory;
    }
    return request;
}

NewTargetValidation new_target_validation(const model::PendingProject& pending, const model::NewTarget& request) {
    const auto created = model::create_target(pending, request);
    if (!created) {
        return {.ok_enabled = false, .error = created.error()};
    }
    return {.ok_enabled = true};
}

NewTargetDialog::NewTargetDialog(model::PendingProject pending, std::size_t directory, QWidget* parent)
    : QDialog(parent), pending_(std::move(pending)), directory_(directory) {
    ui_.setupUi(this);
    const auto& directories = pending_.project.directories();
    if (directory_ < directories.size()) {
        ui_.selected_directory->setText(
            tr("Selected directory (%1)").arg(QString::fromStdString(directories[directory_].source_path)));
    }
    connect(ui_.name, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.subdirectory, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.new_subdirectory, &QRadioButton::toggled, this, [this] { validate(); });
    connect(ui_.type, &QComboBox::currentIndexChanged, this, [this] { validate(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

model::NewTarget NewTargetDialog::request() const {
    return new_target_request({.name = trimmed_text(*ui_.name),
                               .type_index = ui_.type->currentIndex(),
                               .new_subdirectory = ui_.new_subdirectory->isChecked(),
                               .subdirectory = trimmed_text(*ui_.subdirectory)},
                              directory_);
}

void NewTargetDialog::validate() {
    const auto validation = new_target_validation(pending_, request());
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(validation.ok_enabled);
    ui_.error->setText(QString::fromStdString(validation.error));
}

}  // namespace agentic_cmake::gui
