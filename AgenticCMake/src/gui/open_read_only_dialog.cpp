#include "gui/open_read_only_dialog.h"

#include <filesystem>
#include <system_error>

#include <QCoreApplication>
#include <QFileDialog>
#include <QPushButton>
#include <QUrl>

#include "gui/build_folder_filter.h"

namespace agentic_cmake::gui {

namespace {

QString tr_dialog(const char* text) { return QCoreApplication::translate("OpenReadOnlyDialog", text); }

OpenReadOnlyCheck refused(const QString& message) { return {.ok = false, .message = message}; }

OpenReadOnlyCheck check_url(const QString& text) {
    const QUrl url(text);
    const auto scheme = url.scheme().toLower();
    if (scheme != "http" && scheme != "https") {
        return refused(tr_dialog("Only http:// and https:// URLs can be opened, not %1://.")
                           .arg(text.left(text.indexOf("://"))));
    }
    if (!url.isValid() || url.host().isEmpty()) {
        return refused(tr_dialog("This URL has no host: %1").arg(text));
    }
    return {.ok = true, .message = {}};
}

OpenReadOnlyCheck check_local_file(const QString& text) {
    const std::filesystem::path path = text.toStdString();
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) {
        return refused(tr_dialog("This is a folder, a CMakeLists.txt is expected: %1").arg(text));
    }
    if (!std::filesystem::is_regular_file(path, error)) {
        return refused(tr_dialog("This file does not exist: %1").arg(text));
    }
    if (path.filename() != "CMakeLists.txt") {
        return refused(tr_dialog("This file is not a CMakeLists.txt: %1").arg(text));
    }
    return {.ok = true, .message = {}};
}

}  // namespace

OpenReadOnlyCheck open_read_only_check(const QString& text) {
    const auto trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return refused(tr_dialog("Type the path of a CMakeLists.txt or the URL of a project."));
    }
    return trimmed.contains("://") ? check_url(trimmed) : check_local_file(trimmed);
}

OpenReadOnlyDialog::OpenReadOnlyDialog(QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    connect(ui_.location, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.browse, &QPushButton::clicked, this, [this] { browse(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

QString OpenReadOnlyDialog::location() const { return ui_.location->text().trimmed(); }

void OpenReadOnlyDialog::validate() {
    const auto check = open_read_only_check(ui_.location->text());
    ui_.message->setText(check.message);
    ui_.message->setVisible(!check.message.isEmpty());
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(check.ok);
}

void OpenReadOnlyDialog::browse() {
    QFileDialog dialog(this, tr_dialog("Open CMakeLists.txt"), ui_.location->text(),
                       tr_dialog("CMake files (CMakeLists.txt)"));
    dialog.setOptions(browse_dialog_options());
    dialog.setFileMode(QFileDialog::ExistingFile);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        ui_.location->setText(dialog.selectedFiles().front());
    }
}

}  // namespace agentic_cmake::gui
