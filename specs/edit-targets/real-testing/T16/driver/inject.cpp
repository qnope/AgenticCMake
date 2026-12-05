// Preloaded into the real AgenticCMake binary: drives File > New project... like a user, offscreen.
// Env: T16_OUT (screenshot folder), T16_SCENARIO (valid|bad_name|non_empty|write_fail|browse|cancel),
//      T16_NAME, T16_PARENT, T16_OPEN_FIRST (a source folder opened first through File > Open, optional).
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <cstdio>
#include <functional>

namespace {

QString out(const QString& file) { return qEnvironmentVariable("T16_OUT") + "/" + file; }

void log(const QString& text) {
    std::fprintf(stderr, "[T16] %s\n", qPrintable(text));
    std::fflush(stderr);
}

QMainWindow* main_window() {
    for (auto* widget : QApplication::topLevelWidgets()) {
        if (auto* window = qobject_cast<QMainWindow*>(widget)) {
            return window;
        }
    }
    return nullptr;
}

QDialog* dialog_named(const QString& name) {
    for (auto* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<QDialog*>(widget); dialog && dialog->isVisible() &&
                                                            dialog->objectName() == name) {
            return dialog;
        }
    }
    return nullptr;
}

QMessageBox* visible_box() {
    for (auto* widget : QApplication::topLevelWidgets()) {
        if (auto* box = qobject_cast<QMessageBox*>(widget); box && box->isVisible()) {
            return box;
        }
    }
    return nullptr;
}

void later(int ms, std::function<void()> f) { QTimer::singleShot(ms, qApp, std::move(f)); }

void grab_window(const QString& file) {
    auto* window = main_window();
    window->grab().save(out(file));
    log("main window title: " + window->windowTitle() + " -> " + file);
}

void report_dialog(QDialog* dialog, const QString& file) {
    auto* ok = dialog->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
    auto* message = dialog->findChild<QLabel*>("message");
    log(QString("dialog: OK enabled=%1 message visible=%2 message='%3'")
            .arg(ok->isEnabled())
            .arg(message->isVisible())
            .arg(message->text()));
    dialog->grab().save(out(file));
}

void fill_and_act() {
    auto* dialog = dialog_named("NewProjectDialog");
    if (!dialog) {
        log("ERROR: new project dialog not shown");
        QApplication::exit(2);
        return;
    }
    log("dialog title: " + dialog->windowTitle());
    report_dialog(dialog, "dialog_empty.png");
    const auto scenario = qEnvironmentVariable("T16_SCENARIO");
    if (scenario == "browse") {
        auto* browse = dialog->findChild<QPushButton*>("browse_parent_folder");
        log("browse button text: " + browse->text());
        later(800, [] {
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (auto* files = qobject_cast<QFileDialog*>(widget); files && files->isVisible()) {
                    log("file dialog shown: " + files->windowTitle() + " dir=" + files->directory().path());
                    files->grab().save(out("browse_file_dialog.png"));
                    files->setDirectory(qEnvironmentVariable("T16_PARENT"));
                    QMetaObject::invokeMethod(files, "accept");
                    later(300, [] {
                        auto* d = dialog_named("NewProjectDialog");
                        log("parent after browse: " + d->findChild<QLineEdit*>("parent_folder")->text());
                        d->findChild<QLineEdit*>("name")->setText("Browsed");
                        report_dialog(d, "dialog_after_browse.png");
                        d->reject();
                        later(300, [] { QApplication::exit(0); });
                    });
                    return;
                }
            }
            log("ERROR: no file dialog");
            QApplication::exit(3);
        });
        browse->click();
        return;
    }
    auto* name = dialog->findChild<QLineEdit*>("name");
    auto* parent = dialog->findChild<QLineEdit*>("parent_folder");
    // Type like a user, one key at a time through the line edit.
    for (auto c : qEnvironmentVariable("T16_NAME")) {
        name->insert(QString(c));
    }
    parent->setText(qEnvironmentVariable("T16_PARENT"));
    report_dialog(dialog, "dialog_filled_" + scenario + ".png");
    auto* ok = dialog->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
    if (scenario == "cancel" || !ok->isEnabled()) {
        dialog->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Cancel)->click();
        later(500, [] { grab_window("window_after_cancel.png"); QApplication::exit(0); });
        return;
    }
    ok->click();
    // Wait for the configure in the background, then for an error box.
    later(500, [] {
        if (auto* box = visible_box()) {
            log("message box: title='" + box->windowTitle() + "' text='" + box->text() + "'");
            box->grab().save(out("error_box.png"));
            grab_window("window_with_error_box.png");
            box->accept();
        }
    });
    later(20000, [] {
        if (auto* box = visible_box()) {
            log("message box at end: title='" + box->windowTitle() + "' text='" + box->text() + "'");
            box->grab().save(out("box_at_end.png"));
        }
        grab_window("window_after_ok.png");
        QApplication::exit(0);
    });
}

void start_new_project() {
    auto* window = main_window();
    window->resize(1400, 850);
    QAction* action = window->findChild<QAction*>("action_new_project");
    if (!action) {
        log("ERROR: no action_new_project");
        QApplication::exit(2);
        return;
    }
    // The File menu as a user sees it.
    auto* file_menu = window->menuBar()->actions().front()->menu();
    QStringList entries;
    for (auto* a : file_menu->actions()) {
        entries << (a->isSeparator() ? "---" : a->text() + " [" + a->shortcut().toString() + "]");
    }
    log("File menu: " + entries.join(" | "));
    file_menu->popup(window->mapToGlobal(QPoint(0, 25)));
    later(300, [file_menu, action] {
        file_menu->grab().save(out("file_menu.png"));
        file_menu->hide();
        later(200, fill_and_act);
        action->trigger();  // modal exec; timers keep running
    });
}

void open_first(const QString& source) {
    auto* window = main_window();
    later(300, [source] {
        auto* dialog = dialog_named("OpenProjectDialog");
        if (!dialog) {
            for (auto* w : QApplication::topLevelWidgets())
                if (w->isVisible()) log("visible top-level: " + QString(w->metaObject()->className()) + " " + w->objectName());
            log("ERROR: open dialog not found");
            QApplication::exit(2);
            return;
        }
        dialog->findChild<QLineEdit*>("cmake_lists_path")->setText(source + "/CMakeLists.txt");
        dialog->findChild<QLineEdit*>("build_folder")->setText(source + "/build");
        dialog->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click();
    });
    window->findChild<QAction*>("action_open")->trigger();
    later(15000, [] {
        grab_window("window_before_new.png");
        start_new_project();
    });
}

void startup() {
    later(1000, [] {
        const auto first = qEnvironmentVariable("T16_OPEN_FIRST");
        if (first.isEmpty()) {
            grab_window("window_start.png");
            start_new_project();
        } else {
            open_first(first);
        }
    });
}

}  // namespace

Q_COREAPP_STARTUP_FUNCTION(startup)
