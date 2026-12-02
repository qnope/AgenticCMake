module;

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QPushButton>

#include "ui_open_project_dialog.h"

#include <QLayout>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

export module agentic_cmake.gui.open_project_dialog;

import agentic_cmake.cmake.build_folder;
import agentic_cmake.gui.build_folder_filter;

export namespace agentic_cmake::gui {

// Asks for a CMakeLists.txt and an optional build folder of its source.
class OpenProjectDialog : public QDialog {
public:
    explicit OpenProjectDialog(QWidget* parent = nullptr) : QDialog(parent) {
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

    std::filesystem::path cmake_lists_path() const { return ui_.cmake_lists_path->text().toStdString(); }

    std::optional<std::filesystem::path> build_folder() const {
        const auto text = ui_.build_folder->text().trimmed();
        if (text.isEmpty()) {
            return std::nullopt;
        }
        return std::filesystem::path(text.toStdString());
    }

private:
    std::filesystem::path source() const { return cmake_lists_path().parent_path(); }

    bool cmake_lists_exists() const {
        std::error_code error;
        return !ui_.cmake_lists_path->text().isEmpty() &&
               std::filesystem::is_regular_file(cmake_lists_path(), error);
    }

    void on_cmake_lists_changed() {
        if (cmake_lists_exists()) {
            const auto folder = cmake::default_build_folder(source());
            ui_.build_folder->setText(folder ? QString::fromStdString(folder->string()) : QString());
        }
        validate();
    }

    // Empty when the build folder is usable, else why not.
    QString build_folder_problem() const {
        const auto folder = build_folder();
        if (!folder) {
            return {};
        }
        const auto checked = cmake::check_build_folder(*folder, source());
        if (checked) {
            return {};
        }
        return QCoreApplication::translate("OpenProjectDialog", "This build folder cannot be used: %1")
            .arg(QString::fromStdString(checked.error()));
    }

    void validate() {
        const bool cmake_ok = cmake_lists_exists();
        const QString problem = cmake_ok ? build_folder_problem() : QString();
        ui_.message->setText(problem);
        ui_.message->setVisible(!problem.isEmpty());
        grow_to_fit();
        ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(cmake_ok && problem.isEmpty());
    }

    // Grows the dialog so the shown message and the fields are never clipped.
    void grow_to_fit() {
        layout()->activate();
        auto fitting = size().expandedTo(sizeHint());
        if (layout()->hasHeightForWidth()) {
            fitting.setHeight(std::max(fitting.height(), layout()->totalHeightForWidth(fitting.width())));
        }
        resize(fitting);
    }

    void browse_cmake_lists() {
        const auto path = QFileDialog::getOpenFileName(
            this, QCoreApplication::translate("OpenProjectDialog", "Open CMakeLists.txt"),
            ui_.cmake_lists_path->text(), QCoreApplication::translate("OpenProjectDialog", "CMake files (CMakeLists.txt)"));
        if (!path.isEmpty()) {
            ui_.cmake_lists_path->setText(path);
        }
    }

    void browse_build_folder() {
        BuildFolderDialog dialog(source(), this);
        if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
            ui_.build_folder->setText(dialog.selectedFiles().front());
        }
    }

    Ui::OpenProjectDialog ui_;
};

}  // namespace agentic_cmake::gui
