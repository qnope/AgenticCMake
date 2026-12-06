#include "gui/new_project_dialog.h"

#include <QCoreApplication>
#include <QFileDialog>
#include <QPushButton>

#include "gui/build_folder_filter.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

NewProjectCheck new_project_check(const QString& name, const QString& parent_folder) {
    const auto checked =
        tool::ProjectTools::check_new_project(name.toStdString(), std::filesystem::path(parent_folder.trimmed().toStdString()));
    if (checked) {
        return {.ok = true, .message = {}};
    }
    return {.ok = false, .message = QString::fromStdString(checked.error())};
}

NewProjectDialog::NewProjectDialog(QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    connect(ui_.name, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.parent_folder, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.browse_parent_folder, &QPushButton::clicked, this, [this] { browse_parent_folder(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

std::string NewProjectDialog::name() const { return ui_.name->text().toStdString(); }

std::filesystem::path NewProjectDialog::parent_folder() const {
    return ui_.parent_folder->text().trimmed().toStdString();
}

void NewProjectDialog::validate() {
    const auto check = new_project_check(ui_.name->text(), ui_.parent_folder->text());
    ui_.message->setText(check.message);
    ui_.message->setVisible(!check.message.isEmpty());
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(check.ok);
}

void NewProjectDialog::browse_parent_folder() {
    QFileDialog dialog(this, QCoreApplication::translate("NewProjectDialog", "Parent folder"),
                       ui_.parent_folder->text());
    dialog.setOptions(browse_dialog_options() | QFileDialog::ShowDirsOnly);
    dialog.setFileMode(QFileDialog::Directory);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        ui_.parent_folder->setText(dialog.selectedFiles().front());
    }
}

}  // namespace agentic_cmake::gui
