#include "gui/open_project_dialog.h"

#include <algorithm>
#include <system_error>

#include <QCoreApplication>
#include <QFileDialog>
#include <QLayout>
#include <QPushButton>

#include "cmake/build_folder.h"
#include "gui/build_folder_filter.h"

namespace agentic_cmake::gui {

std::optional<std::filesystem::path> parse_build_folder(const QString& text) {
    const auto trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return std::nullopt;
    }
    return std::filesystem::path(trimmed.toStdString());
}

bool cmake_lists_exists(const QString& cmake_lists) {
    std::error_code error;
    return !cmake_lists.isEmpty() && std::filesystem::is_regular_file(cmake_lists.toStdString(), error);
}

std::optional<QString> prefilled_build_folder(const QString& cmake_lists) {
    if (!cmake_lists_exists(cmake_lists)) {
        return std::nullopt;
    }
    const auto folder = cmake::default_build_folder(std::filesystem::path(cmake_lists.toStdString()).parent_path());
    return folder ? QString::fromStdString(folder->string()) : QString();
}

std::optional<QString> cmake_lists_of_build_folder(const QString& folder) {
    const auto source = source_of_build_folder(folder.toStdString());
    if (!source) {
        return std::nullopt;
    }
    return QString::fromStdString((*source / "CMakeLists.txt").string());
}

OpenProjectCheck open_project_check(const QString& cmake_lists, const QString& build_text) {
    if (!cmake_lists_exists(cmake_lists)) {
        return {};
    }
    const auto folder = parse_build_folder(build_text);
    if (!folder) {
        return {.ok = true, .message = {}};
    }
    const auto source = std::filesystem::path(cmake_lists.toStdString()).parent_path();
    const auto checked = cmake::check_build_folder(*folder, source);
    if (checked) {
        return {.ok = true, .message = {}};
    }
    return {.ok = false,
            .message = QCoreApplication::translate("OpenProjectDialog", "This build folder cannot be used: %1")
                           .arg(QString::fromStdString(checked.error()))};
}

OpenProjectDialog::OpenProjectDialog(QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    ui_.message->hide();
    connect(ui_.cmake_lists_path, &QLineEdit::textChanged, this, [this] { on_cmake_lists_changed(); });
    connect(ui_.build_folder, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.browse_cmake_lists, &QPushButton::clicked, this, [this] { browse_cmake_lists(); });
    connect(ui_.browse_build_folder, &QPushButton::clicked, this, [this] { browse_build_folder(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

std::filesystem::path OpenProjectDialog::cmake_lists_path() const {
    return ui_.cmake_lists_path->text().toStdString();
}

std::optional<std::filesystem::path> OpenProjectDialog::build_folder() const {
    return parse_build_folder(ui_.build_folder->text());
}

std::filesystem::path OpenProjectDialog::source() const { return cmake_lists_path().parent_path(); }

void OpenProjectDialog::on_cmake_lists_changed() {
    if (const auto folder = prefilled_build_folder(ui_.cmake_lists_path->text())) {
        ui_.build_folder->setText(*folder);
    }
    validate();
}

void OpenProjectDialog::validate() {
    const auto check = open_project_check(ui_.cmake_lists_path->text(), ui_.build_folder->text());
    ui_.message->setText(check.message);
    ui_.message->setVisible(!check.message.isEmpty());
    grow_to_fit();
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(check.ok);
}

void OpenProjectDialog::grow_to_fit() {
    layout()->activate();
    auto fitting = size().expandedTo(sizeHint());
    if (layout()->hasHeightForWidth()) {
        fitting.setHeight(std::max(fitting.height(), layout()->totalHeightForWidth(fitting.width())));
    }
    resize(fitting);
}

void OpenProjectDialog::browse_cmake_lists() {
    QFileDialog dialog(this, QCoreApplication::translate("OpenProjectDialog", "Open CMakeLists.txt"),
                       ui_.cmake_lists_path->text(),
                       QCoreApplication::translate("OpenProjectDialog", "CMake files (CMakeLists.txt)"));
    dialog.setOptions(browse_dialog_options());
    dialog.setFileMode(QFileDialog::ExistingFile);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        ui_.cmake_lists_path->setText(dialog.selectedFiles().front());
    }
}

void OpenProjectDialog::browse_build_folder() {
    BuildFolderDialog dialog(source(), this);
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) {
        return;
    }
    const auto folder = dialog.selectedFiles().front();
    if (!cmake_lists_exists(ui_.cmake_lists_path->text())) {
        if (const auto cmake_lists = cmake_lists_of_build_folder(folder)) {
            ui_.cmake_lists_path->setText(*cmake_lists);
        }
    }
    ui_.build_folder->setText(folder);
}

}  // namespace agentic_cmake::gui
