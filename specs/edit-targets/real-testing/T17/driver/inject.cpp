// Preloaded into the real AgenticCMake binary (build/test): drives the A1 scenario of T17 like a user, offscreen.
// Env: T17_OUT (screenshot folder), T17_PARENT (empty parent folder of the new project).
#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QStatusBar>
#include <QTableView>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <cstdio>
#include <functional>

namespace {

using Step = std::function<void()>;

QString out(const QString& file) { return qEnvironmentVariable("T17_OUT") + "/" + file; }
QString project_dir() { return qEnvironmentVariable("T17_PARENT") + "/My_App"; }

void log(const QString& text) {
    std::fprintf(stderr, "[T17] %s\n", qPrintable(text));
    std::fflush(stderr);
}

void later(int ms, Step f) { QTimer::singleShot(ms, qApp, std::move(f)); }

QMainWindow* window() {
    for (auto* w : QApplication::topLevelWidgets())
        if (auto* m = qobject_cast<QMainWindow*>(w)) return m;
    return nullptr;
}

QDialog* dialog_named(const QString& name) {
    for (auto* w : QApplication::topLevelWidgets())
        if (auto* d = qobject_cast<QDialog*>(w); d && d->isVisible() && d->objectName() == name) return d;
    return nullptr;
}

QMessageBox* visible_box() {
    for (auto* w : QApplication::topLevelWidgets())
        if (auto* b = qobject_cast<QMessageBox*>(w); b && b->isVisible()) return b;
    return nullptr;
}

QAction* action(const char* name) { return window()->findChild<QAction*>(name); }
QTreeView* tree() { return window()->findChild<QWidget*>("ProjectTreePanel")->findChild<QTreeView*>("tree"); }
QWidget* target_panel() { return window()->findChild<QWidget*>("TargetDetailsPanel"); }
QWidget* variables_panel() { return window()->findChild<QWidget*>("VariablesPanel"); }

void grab(const QString& file) {
    window()->grab().save(out(file));
    log("screenshot " + file + " (title: " + window()->windowTitle() + ")");
}

void fail(const QString& text) {
    log("ERROR: " + text);
    grab("error_state.png");
    QApplication::exit(2);
}

void report_edit_actions(const QString& when) {
    auto* u = action("action_undo");
    auto* r = action("action_redo");
    log(QString("%1: Undo='%2' enabled=%3 [%4] | Redo='%5' enabled=%6 [%7]")
            .arg(when, u->text())
            .arg(u->isEnabled())
            .arg(u->shortcut().toString(), r->text())
            .arg(r->isEnabled())
            .arg(r->shortcut().toString()));
}

void dump_tree(const QString& when, const QModelIndex& parent = {}, int depth = 0) {
    auto* m = tree()->model();
    if (depth == 0) log("tree " + when + ":");
    for (int row = 0; row < m->rowCount(parent); ++row) {
        const auto i = m->index(row, 0, parent);
        const bool bold = i.data(Qt::FontRole).value<QFont>().bold();
        log(QString("  %1%2%3").arg(QString(depth * 2, ' '), i.data().toString(), bold ? "  [BOLD]" : ""));
        dump_tree(when, i, depth + 1);
    }
}

QModelIndex node(const QString& text, const QModelIndex& parent = {}) {
    auto* m = tree()->model();
    for (int row = 0; row < m->rowCount(parent); ++row) {
        const auto i = m->index(row, 0, parent);
        if (i.data().toString() == text) return i;
        if (auto f = node(text, i); f.isValid()) return f;
    }
    return {};
}

void dump_graph(const QString& when) {
    auto* view = window()->findChild<QWidget*>("DependencyGraphPanel")->findChild<QGraphicsView*>("view");
    QStringList items;
    for (auto* item : view->scene()->items()) {
        if (auto* t = qgraphicsitem_cast<QGraphicsSimpleTextItem*>(item))
            items << t->text() + (t->font().bold() ? "[BOLD]" : "");
        else if (auto* t2 = qgraphicsitem_cast<QGraphicsTextItem*>(item))
            items << t2->toPlainText() + (t2->font().bold() ? "[BOLD]" : "");
    }
    items.sort();
    log("graph " + when + ": " + items.join(", "));
}

void dump_file(const QString& rel) {
    QFile f(project_dir() + "/" + rel);
    if (!f.open(QIODevice::ReadOnly)) {
        log("disk " + rel + ": <missing>");
        return;
    }
    log("disk " + rel + ":\n" + QString::fromUtf8(f.readAll()) + "<EOF>");
}

void dump_disk(const QString& when) {
    log("---- disk " + when);
    dump_file("CMakeLists.txt");
    dump_file("src/CMakeLists.txt");
    dump_file("vcpkg.json");
    log("disk src/ files: " + QDir(project_dir() + "/src").entryList(QDir::Files).join(", "));
}

void state(const QString& when, const QString& shot) {
    report_edit_actions(when);
    dump_tree(when);
    dump_graph(when);
    grab(shot);
}

// Waits for the background load to end: File > Open is enabled again and the status bar is empty.
void wait_loaded(Step then, int waited = 0) {
    later(300, [then, waited] {
        if (auto* box = visible_box()) {
            log("message box: '" + box->windowTitle() + "' '" + box->text() + "'");
            box->grab().save(out(QString("box_%1.png").arg(waited)));
            box->accept();
        }
        if (action("action_open")->isEnabled() && window()->statusBar()->currentMessage().isEmpty()) {
            later(300, then);
        } else if (waited > 60000) {
            fail("load did not end");
        } else {
            wait_loaded(then, waited + 300);
        }
    });
}

// Clicks the menu entry `act` of the menu bar menu number `menu_number`, as a user, and screenshots the menu.
void click_menu(int menu_number, QAction* act, const QString& shot) {
    auto* menu = window()->menuBar()->actions().at(menu_number)->menu();
    menu->popup(window()->mapToGlobal(QPoint(menu_number * 50, 25)));
    later(300, [menu, act, shot] {
        menu->grab().save(out(shot));
        QStringList entries;
        for (auto* a : menu->actions())
            entries << (a->isSeparator() ? "---"
                                         : QString("%1 [%2]%3").arg(a->text(), a->shortcut().toString(),
                                                                    a->isEnabled() ? "" : " (disabled)"));
        log("menu " + shot + ": " + entries.join(" | "));
        QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(act).center());
        if (menu->isVisible()) menu->hide();
    });
}

// Right click on a tree node: screenshots the context menu, then clicks `entry` (or closes the menu if empty).
void context_menu(const QString& node_text, const QString& entry, const QString& shot, Step after_click) {
    const auto i = node(node_text);
    if (!i.isValid()) return fail("no node " + node_text);
    tree()->setCurrentIndex(i);
    const auto pos = tree()->visualRect(i).center();
    later(300, [entry, shot, after_click] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) return fail("no context menu");
        QStringList entries;
        QAction* target = nullptr;
        for (auto* a : menu->actions()) {
            entries << a->text() + (a->isEnabled() ? "" : " (disabled)");
            if (a->text() == entry) target = a;
        }
        log("context menu " + shot + ": " + entries.join(" | "));
        menu->grab().save(out(shot));
        window()->grab().save(out("window_" + shot));
        if (target && target->isEnabled()) {
            later(0, after_click);
            QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(target).center());
        } else {
            if (target) QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(target).center());
            later(200, [menu, after_click] {
                log(QString("menu still visible after click on disabled entry: %1").arg(menu->isVisible()));
                if (menu->isVisible()) menu->close();
                later(200, after_click);
            });
        }
    });
    QContextMenuEvent event(QContextMenuEvent::Mouse, pos, tree()->viewport()->mapToGlobal(pos));
    QApplication::sendEvent(tree()->viewport(), &event);
}

void select_target(const QString& name) {
    const auto i = node(name);
    if (!i.isValid()) return fail("no node " + name);
    QTest::mouseClick(tree()->viewport(), Qt::LeftButton, {}, tree()->visualRect(i).center());
}

void report_target_panel(const QString& when) {
    auto* p = target_panel();
    QStringList s;
    for (const char* n : {"name_edit", "type_edit", "add", "remove", "apply", "cancel"}) {
        auto* w = p->findChild<QWidget*>(n);
        s << QString("%1 visible=%2 enabled=%3").arg(n).arg(w->isVisible()).arg(w->isEnabled());
    }
    log("target panel " + when + ": " + s.join("; ") +
        " | name label='" + p->findChild<QLabel*>("name")->text() + "' error='" +
        p->findChild<QLabel*>("error")->text() + "'");
}

void key(Qt::Key k, Qt::KeyboardModifiers mods, const QString& what) {
    window()->activateWindow();
    QApplication::setActiveWindow(window());
    log(QString("active window is main window: %1").arg(QApplication::activeWindow() == window()));
    QWidget* focus = QApplication::focusWidget() ? QApplication::focusWidget() : tree();
    log("key " + what + " sent to " + QString(focus->metaObject()->className()) + " " + focus->objectName());
    QTest::keyClick(focus, k, mods);
}

// ---------------- scenario steps ----------------
void step_read_only();
void step_variables();
void step_target_panel_edit();
void step_delete_target();
void step_undo_apply();
void step_apply();
void step_redo();
void step_undo();
void step_new_target();

// Waits for the visible dialog `name`, then gives it to `then`.
void wait_dialog(const QString& name, std::function<void(QDialog*)> then, int waited = 0) {
    later(200, [name, then, waited] {
        if (auto* d = dialog_named(name)) return then(d);
        if (waited > 5000) return fail("no dialog " + name);
        wait_dialog(name, then, waited + 200);
    });
}

void step_new_project() {
    report_edit_actions("start");
    grab("01_start.png");
    wait_dialog("NewProjectDialog", [](QDialog* d) {
        auto* name = d->findChild<QLineEdit*>("name");
        name->setFocus();
        QTest::keyClicks(name, "My_App");
        d->findChild<QLineEdit*>("parent_folder")->setText(qEnvironmentVariable("T17_PARENT"));
        d->grab().save(out("02_new_project_dialog.png"));
        auto* ok = d->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
        log(QString("new project dialog OK enabled=%1").arg(ok->isEnabled()));
        ok->click();
        wait_loaded([] {
            state("after new project", "03_new_project_loaded.png");
            dump_disk("after new project");
            step_new_target();
        });
    });
    click_menu(0, action("action_new_project"), "00_file_menu.png");
}

void step_new_target() {
    context_menu("src", "New target…", "04_context_menu_src.png", [] {
        later(300, [] {
            auto* d = dialog_named("NewTargetDialog");
            if (!d) return fail("no new target dialog");
            auto* name = d->findChild<QLineEdit*>("name");
            name->setFocus();
            QTest::keyClicks(name, "lib");
            auto* type = d->findChild<QComboBox*>("type");
            type->setCurrentIndex(type->findText(qEnvironmentVariable("T17_TYPE", "Static library")));
            log(QString("new target dialog: type='%1' selected_directory checked=%2 error='%3'")
                    .arg(type->currentText())
                    .arg(d->findChild<QRadioButton*>("selected_directory")->isChecked())
                    .arg(d->findChild<QLabel*>("error")->text()));
            d->grab().save(out("05_new_target_dialog.png"));
            d->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click();
            later(500, [] {
                state("after new target lib", "06_lib_added.png");
                dump_disk("after new target (must be unchanged)");
                step_undo();
            });
        });
    });
}

void step_undo() {
    click_menu(1, action("action_undo"), "07_edit_menu_before_undo.png");
    later(800, [] {
        state("after Edit > Undo", "08_after_undo.png");
        step_redo();
    });
}

void step_redo() {
    click_menu(1, action("action_redo"), "09_edit_menu_before_redo.png");
    later(800, [] {
        state("after Edit > Redo", "10_after_redo.png");
        step_apply();
    });
}

void step_apply() {
    select_target("lib");
    later(500, [] {
        report_target_panel("lib selected (pending)");
        grab("11_lib_selected.png");
        auto* apply = target_panel()->findChild<QPushButton*>("apply");
        QTest::mouseClick(apply, Qt::LeftButton);
        later(50, [] { log("status right after Apply: '" + window()->statusBar()->currentMessage() + "'"); grab("12_applying.png"); });
        wait_loaded([] {
            dump_disk("after Apply");
            state("after Apply + reload", "13_after_apply.png");
            report_target_panel("after Apply");
            step_undo_apply();
        });
    });
}

void step_undo_apply() {
    click_menu(1, action("action_undo"), "14_edit_menu_undo_apply.png");
    wait_loaded([] {
        dump_disk("after Undo Apply");
        state("after Undo of Apply", "15_after_undo_apply.png");
        click_menu(1, action("action_redo"), "16_edit_menu_redo_apply.png");
        wait_loaded([] {
            dump_disk("after Redo Apply");
            state("after Redo of Apply", "17_after_redo_apply.png");
            step_delete_target();
        });
    });
}

void step_delete_target() {
    context_menu("lib", "Delete target", "18_context_menu_lib.png", [] {
        later(500, [] {
            if (auto* box = visible_box()) {
                log("box: " + box->text());
                box->grab().save(out("18b_box.png"));
                box->accept();
            }
            state("after Delete target", "19_after_delete.png");
            dump_disk("after Delete target (must be unchanged)");
            tree()->setFocus();
            key(Qt::Key_Z, Qt::ControlModifier, "Ctrl+Z");
            later(500, [] {
                state("after Ctrl+Z of delete", "20_after_ctrl_z_delete.png");
                step_target_panel_edit();
            });
        });
    });
}

void step_target_panel_edit() {
    select_target("lib");
    later(500, [] {
        report_target_panel("lib selected (applied)");
        auto* type = target_panel()->findChild<QComboBox*>("type_edit");
        log("type_edit current='" + type->currentText() + "'");
        type->setFocus();
        QTest::keyClick(type, Qt::Key_Down);  // like a user choosing the next type with the keyboard
        later(500, [] {
            log("type_edit after Down='" + target_panel()->findChild<QComboBox*>("type_edit")->currentText() + "'");
            report_target_panel("after retype");
            state("after retype in Target panel", "21_after_retype.png");
            auto* name = target_panel()->findChild<QLineEdit*>("name_edit");
            if (qEnvironmentVariable("T17_RENAME", "1") == "1") {
                name->setFocus();
                name->selectAll();
                QTest::keyClicks(name, "core");
                QTest::keyClick(name, Qt::Key_Return);
            } else {
                log("rename skipped (T17_RENAME=0)");
            }
            later(500, [] {
                state("after rename to core", "22_after_rename.png");
                report_target_panel("after rename");
                tree()->setFocus();
                key(Qt::Key_Z, Qt::ControlModifier, "Ctrl+Z");
                later(500, [] {
                    state("after Ctrl+Z (rename undone)", "23_after_ctrl_z.png");
                    report_target_panel("after Ctrl+Z");
                    key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier, "Ctrl+Shift+Z");
                    later(500, [] {
                        state("after Ctrl+Shift+Z (rename redone)", "24_after_ctrl_shift_z.png");
                        report_target_panel("after Ctrl+Shift+Z");
                        step_variables();
                    });
                });
            });
        });
    });
}

void step_variables() {
    auto* table = variables_panel()->findChild<QTableView*>("table");
    auto* m = table->model();
    QModelIndex value;
    for (int row = 0; row < m->rowCount(); ++row)
        if (m->index(row, 0).data().toString() == "CMAKE_BUILD_TYPE") value = m->index(row, 1);
    if (!value.isValid()) {
        QStringList names;
        for (int row = 0; row < m->rowCount(); ++row) names << m->index(row, 0).data().toString();
        return fail("no CMAKE_BUILD_TYPE among " + names.join(","));
    }
    log("variable CMAKE_BUILD_TYPE before='" + value.data().toString() + "'");
    table->scrollTo(value);
    table->setCurrentIndex(value);
    table->edit(value);
    later(300, [table, value] {
        auto* editor = QApplication::focusWidget();
        log("variable editor: " + QString(editor ? editor->metaObject()->className() : "none"));
        if (auto* line = qobject_cast<QLineEdit*>(editor)) {
            line->selectAll();
            QTest::keyClicks(line, "MinSizeRel");
            QTest::keyClick(line, Qt::Key_Return);
        } else if (auto* combo = qobject_cast<QComboBox*>(editor)) {
            combo->setEditText("MinSizeRel");
            QTest::keyClick(combo, Qt::Key_Return);
        }
        later(500, [table, value] {
            log("variable after edit='" + value.data().toString() + "' bold=" +
                QString::number(value.data(Qt::FontRole).value<QFont>().bold()));
            state("after variable edit", "25_after_variable_edit.png");
            table->setFocus();
            key(Qt::Key_Z, Qt::ControlModifier, "Ctrl+Z");
            later(500, [table, value] {
                log("variable after Ctrl+Z='" + value.data().toString() + "' bold=" +
                    QString::number(value.data(Qt::FontRole).value<QFont>().bold()));
                state("after Ctrl+Z of variable", "26_after_variable_undo.png");
                key(Qt::Key_Z, Qt::ControlModifier, "Ctrl+Z (second, the rename)");
                later(500, [table, value] {
                    state("after second Ctrl+Z", "27_after_second_undo.png");
                    key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier, "Ctrl+Shift+Z");
                    key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier, "Ctrl+Shift+Z");
                    later(500, [value] {
                        log("variable after 2x Ctrl+Shift+Z='" + value.data().toString() + "'");
                        state("after 2x Ctrl+Shift+Z", "28_after_redo_twice.png");
                        step_read_only();
                    });
                });
            });
        });
    });
}

void step_read_only() {
    if (qEnvironmentVariable("T17_CLEAR_SELECTION") == "1") {
        tree()->selectionModel()->clearCurrentIndex();
        tree()->selectionModel()->clearSelection();
        log("selection cleared before read-only open; target panel page: " +
            target_panel()->findChild<QWidget*>("pages")->property("currentIndex").toString());
    }
    wait_dialog("OpenReadOnlyDialog", [](QDialog* d) {
        d->findChild<QLineEdit*>("location")->setText(project_dir() + "/CMakeLists.txt");
        d->grab().save(out("30_read_only_dialog.png"));
        d->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click();
        wait_loaded([] {
            state("after Open read-only", "31_read_only_loaded.png");
            click_menu(1, action("action_undo"), "32_edit_menu_read_only.png");
            later(500, [] {
                state("after clicking disabled Undo", "33_read_only_after_undo_click.png");
                context_menu("src", "New target…", "34_context_menu_src_read_only.png", [] {
                    later(300, [] {
                        log(QString("dialog after read-only New target: %1").arg(dialog_named("NewTargetDialog") != nullptr));
                        const auto lib = node("lib").isValid() ? "lib" : "core";
                        context_menu(lib, "Delete target", "35_context_menu_target_read_only.png", [lib] {
                            later(300, [lib] {
                                select_target(lib);
                                later(500, [] {
                                    report_target_panel("read-only");
                                    auto* table = variables_panel()->findChild<QTableView*>("table");
                                    log(QString("variables table rows=%1 edit triggers=%2 cancel enabled=%3 configure enabled=%4")
                                            .arg(table->model()->rowCount())
                                            .arg(int(table->editTriggers()))
                                            .arg(variables_panel()->findChild<QPushButton*>("cancel")->isEnabled())
                                            .arg(variables_panel()->findChild<QPushButton*>("configure")->isEnabled()));
                                    if (table->model()->rowCount() > 0) {
                                        auto i = table->model()->index(0, 1);
                                        log(QString("variables cell flags editable=%1").arg(bool(i.flags() & Qt::ItemIsEditable)));
                                    }
                                    tree()->setFocus();
                                    key(Qt::Key_Z, Qt::ControlModifier, "Ctrl+Z in read-only");
                                    later(500, [] {
                                        state("read-only final", "36_read_only_target_selected.png");
                                        dump_disk("final");
                                        QApplication::exit(0);
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
    });
    click_menu(0, action("action_open_read_only"), "29_file_menu_read_only.png");
}

void startup() {
    later(1500, [] {
        window()->resize(1500, 900);
        window()->activateWindow();
        later(300, step_new_project);
    });
}

}  // namespace

Q_COREAPP_STARTUP_FUNCTION(startup)
