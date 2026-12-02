module;

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QPushButton>

#include "ui_open_project_dialog.h"

#include <QLayout>

export module agentic_cmake.gui.open_project_dialog;

import std;

import agentic_cmake.cmake.build_folder;
import agentic_cmake.gui.build_folder_filter;

export namespace agentic_cmake::gui {

// Whether the dialog may be accepted, and why not.
struct OpenProjectCheck {
    bool ok = false;
    QString message;  // empty unless the build folder cannot be used
};

// The build folder typed in the field, or none when it is blank.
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

// The text the build folder field gets when the CMakeLists.txt path changes: the default build folder of
// its source, or empty when it has none; nothing when the CMakeLists.txt does not exist.
std::optional<QString> prefilled_build_folder(const QString& cmake_lists) {
    if (!cmake_lists_exists(cmake_lists)) {
        return std::nullopt;
    }
    const auto folder = cmake::default_build_folder(std::filesystem::path(cmake_lists.toStdString()).parent_path());
    return folder ? QString::fromStdString(folder->string()) : QString();
}

// Accepts an existing CMakeLists.txt with no build folder or a usable build folder of its source.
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

    std::optional<std::filesystem::path> build_folder() const { return parse_build_folder(ui_.build_folder->text()); }

private:
    std::filesystem::path source() const { return cmake_lists_path().parent_path(); }

    void on_cmake_lists_changed() {
        if (const auto folder = prefilled_build_folder(ui_.cmake_lists_path->text())) {
            ui_.build_folder->setText(*folder);
        }
        validate();
    }

    void validate() {
        const auto check = open_project_check(ui_.cmake_lists_path->text(), ui_.build_folder->text());
        ui_.message->setText(check.message);
        ui_.message->setVisible(!check.message.isEmpty());
        grow_to_fit();
        ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(check.ok);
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
