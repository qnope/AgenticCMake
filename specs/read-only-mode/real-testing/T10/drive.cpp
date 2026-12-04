// Drives the "Open read-only / remote" dialog like a user: types texts, presses Browse, and saves screenshots.
#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <cstdio>

#include "gui/open_read_only_dialog.h"

using agentic_cmake::gui::OpenReadOnlyDialog;
using agentic_cmake::gui::open_read_only_check;

namespace {

void report(OpenReadOnlyDialog& dialog, const QString& name) {
    auto* ok = dialog.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
    auto* message = dialog.findChild<QLabel*>("message");
    dialog.grab().save(QString("shot_%1.png").arg(name));
    std::printf("[%s] text='%s' OK=%s message_visible=%d message='%s' location()='%s'\n", qPrintable(name),
                qPrintable(dialog.findChild<QLineEdit*>("location")->text()), ok->isEnabled() ? "enabled" : "disabled",
                message->isVisible(), qPrintable(message->text()), qPrintable(dialog.location()));
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const auto here = QDir::currentPath();
    const QList<QPair<QString, QString>> cases = {
        {"empty", ""},
        {"blank", "   "},
        {"local_existing", here + "/sample/CMakeLists.txt"},
        {"local_existing_spaces", "  " + here + "/sample/CMakeLists.txt  "},
        {"local_missing", here + "/sample/missing/CMakeLists.txt"},
        {"local_directory", here + "/sample"},
        {"local_other_file", here + "/sample/notes.txt"},
        {"https_github", "https://github.com/o/r"},
        {"http_url", "http://example.com/CMakeLists.txt"},
        {"HTTPS_upper", "HTTPS://github.com/o/r"},
        {"ftp", "ftp://host/CMakeLists.txt"},
        {"file_scheme", "file:///tmp/CMakeLists.txt"},
        {"https_no_host", "https://"},
        {"relative_missing", "nothing/CMakeLists.txt"},
    };
    OpenReadOnlyDialog dialog;
    dialog.show();
    report(dialog, "initial");
    auto* edit = dialog.findChild<QLineEdit*>("location");
    for (const auto& [name, text] : cases) {
        edit->setText(text);
        report(dialog, name);
    }
    // Pure check used by the dialog.
    for (const auto& [name, text] : cases) {
        const auto check = open_read_only_check(text);
        std::printf("check(%s): ok=%d message='%s'\n", qPrintable(name), check.ok, qPrintable(check.message));
    }
    // Browse button: pick sample/CMakeLists.txt in the file dialog.
    edit->setText(here + "/sample/");
    QTimer::singleShot(300, [&] {
        QFileDialog* file_dialog = nullptr;
        for (auto* w : QApplication::topLevelWidgets()) {
            if (auto* f = qobject_cast<QFileDialog*>(w); f != nullptr && f->isVisible()) file_dialog = f;
        }
        if (file_dialog == nullptr) {
            std::printf("browse: no QFileDialog opened (active modal: %s)\n",
                        QApplication::activeModalWidget() ? QApplication::activeModalWidget()->metaObject()->className()
                                                          : "none");
            if (QApplication::activeModalWidget()) QApplication::activeModalWidget()->close();
            return;
        }
        std::printf("browse: QFileDialog title='%s' filters='%s'\n", qPrintable(file_dialog->windowTitle()),
                    qPrintable(file_dialog->nameFilters().join("|")));
        file_dialog->grab().save("shot_browse_file_dialog.png");
        // Type the file name in the file dialog and press its Open button, like a user.
        auto* name_edit = file_dialog->findChild<QLineEdit*>("fileNameEdit");
        std::printf("browse: directory='%s' name edit found=%d\n", qPrintable(file_dialog->directory().absolutePath()),
                    name_edit != nullptr);
        name_edit->setText("CMakeLists.txt");
        auto* open = file_dialog->findChild<QDialogButtonBox*>("buttonBox")->button(QDialogButtonBox::Open);
        std::printf("browse: Open enabled=%d\n", open->isEnabled());
        file_dialog->grab().save("shot_browse_file_dialog_typed.png");
        open->click();
        QTimer::singleShot(300, [&] {
            for (auto* w : QApplication::topLevelWidgets()) {
                if (auto* f = qobject_cast<QFileDialog*>(w); f != nullptr && f->isVisible()) {
                    std::printf("browse: file dialog still open after Open, closing it\n");
                    f->grab().save("shot_browse_still_open.png");
                    f->reject();
                }
            }
        });
    });
    dialog.findChild<QPushButton*>("browse")->click();
    report(dialog, "after_browse");
    // Accept with OK.
    QTimer::singleShot(0, [&] { dialog.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click(); });
    const int result = dialog.exec();
    std::printf("exec result after OK click: %d (Accepted=%d) location='%s'\n", result, QDialog::Accepted,
                qPrintable(dialog.location()));
    // The form's widgets: no build folder field.
    std::printf("line edits in dialog: %lld\n", static_cast<long long>(dialog.findChildren<QLineEdit*>().size()));
    for (auto* w : dialog.findChildren<QWidget*>()) {
        if (!w->objectName().isEmpty() && !w->objectName().startsWith("qt_"))
            std::printf("  widget %s (%s)\n", qPrintable(w->objectName()), w->metaObject()->className());
    }
    return 0;
}
