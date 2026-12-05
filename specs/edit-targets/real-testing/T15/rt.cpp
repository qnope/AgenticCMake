// Real test of T15: reads work/ (a copy of template/) with the static reader, builds an EditSession on a
// CommandStack, shows TargetDetailsPanel offscreen on it, selects targets through a project tree selection model,
// and uses the edit controls like a user. Apply runs apply_edits with a real cmake reconfigure of work/.
// usage: rt <work folder> <shots folder>
#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QtTest/QTest>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <fstream>
#include <sstream>
#include <string>

#include "gui/link_package_dialog.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/apply_command.h"
#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/project_tree_model.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "[ok]  " : "[FAIL]", what);
    std::fflush(stdout);
    if (!ok) ++failures;
}
static std::string out, work;
static void shot(QWidget* w, const char* name) {
    QApplication::processEvents();
    w->grab().save(QString::fromStdString(out + "/" + name));
    std::printf("  screenshot %s\n", name);
}
static std::string slurp(const std::string& p) {
    std::ifstream f(p);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

struct Controls {
    QLineEdit* name_edit;
    QLabel* name;
    QComboBox* type_edit;
    QToolButton* add;
    QPushButton *remove, *apply, *cancel;
    QTreeView* tree;
    QLabel* error;
};
static void state(const Controls& u, const char* when) {
    std::printf("  [%s] name_edit=%d(vis %d,'%s') type_edit=%d(vis %d,'%s') add=%d remove=%d apply=%d cancel=%d error='%s'\n",
                when, u.name_edit->isEnabled(), u.name_edit->isVisible(), u.name_edit->text().toStdString().c_str(),
                u.type_edit->isEnabled(), u.type_edit->isVisible(), u.type_edit->currentText().toStdString().c_str(),
                u.add->isEnabled(), u.remove->isEnabled(), u.apply->isEnabled(), u.cancel->isEnabled(),
                u.error->text().toStdString().c_str());
}
static void dump(QAbstractItemModel* m, const QModelIndex& p = {}, int d = 0) {
    if (!m) { std::printf("  (no model)\n"); return; }
    for (int r = 0; r < m->rowCount(p); ++r) {
        auto v = m->index(r, 0, p), s = m->index(r, 1, p);
        std::printf("  %*s%-24s | %-10s | bold=%d\n", d * 2, "", v.data().toString().toStdString().c_str(),
                    s.data().toString().toStdString().c_str(), v.data(Qt::FontRole).toBool());
        dump(m, v, d + 1);
    }
}
static QModelIndex find(QAbstractItemModel* m, const QString& text, const QModelIndex& p = {}) {
    for (int r = 0; m && r < m->rowCount(p); ++r) {
        auto i = m->index(r, 0, p);
        if (i.data().toString() == text) return i;
        if (auto c = find(m, text, i); c.isValid()) return c;
    }
    return {};
}
static QAction* action(QMenu* menu, const QString& text) {
    for (auto* a : menu->actions())
        if (a->text() == text) return a;
    return nullptr;
}
static QStringList texts(QMenu* menu) {
    QStringList l;
    for (auto* a : menu->actions()) l << (a->isSeparator() ? "----" : a->text());
    return l;
}
static QLineEdit* open_editor(QTreeView* tree) {
    QApplication::processEvents();
    for (auto* e : tree->viewport()->findChildren<QLineEdit*>())
        if (e->isVisible()) return e;
    return nullptr;
}
static void commit(QWidget* editor) {
    QTest::keyClick(editor, Qt::Key_Return);
    QApplication::processEvents();
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    work = argv[1];
    out = argv[2];
    auto read = loader::read_project_statically(loader::local_file_reader(work));
    if (!read) { std::printf("read failed: %s\n", read.error().c_str()); return 2; }
    CommandStack stack;
    EditSession session{stack, PendingProject{.source_folder = work, .project = read->project}};

    gui::ProjectTreePanel tree_panel;
    tree_panel.show_project(read->project, work);
    auto& sel = tree_panel.selection_model();

    gui::TargetDetailsPanel panel;
    panel.resize(560, 560);
    panel.set_selection_model(sel);
    panel.show_session(session);
    // Selects a target in the project tree panel; a target the tree does not have yet (renamed and applied) makes
    // the tree show the pending project first, like the main window does after a reload.
    auto select = [&](const std::string& name) {
        if (!gui::target_index(*sel.model(), name).isValid()) {
            std::printf("  (tree shows the pending project to find %s)\n", name.c_str());
            tree_panel.show_project(session.pending().project, work);
            QApplication::processEvents();
        }
        auto i = gui::target_index(*sel.model(), name);
        std::printf("  select %s: node found=%d\n", name.c_str(), i.isValid());
        sel.setCurrentIndex(i, QItemSelectionModel::ClearAndSelect);
        QApplication::processEvents();
    };
    std::string apply_error;
    panel.on_apply([&] {
        std::printf("  on_apply called\n");
        auto done = apply_edits(session, [&]() -> std::expected<void, std::string> {
            std::string cmd = "cmake -S '" + work + "' -B '" + work + "/build' > '" + out + "/../reconfigure.log' 2>&1";
            int rc = std::system(cmd.c_str());
            std::printf("  reconfigure: cmake exit %d\n", rc);
            if (rc != 0) return std::unexpected("cmake failed with " + std::to_string(rc));
            return {};
        }, [&](const std::string& e) { std::printf("  later error: %s\n", e.c_str()); });
        apply_error = done ? "" : done.error();
        std::printf("  apply_edits: %s\n", done ? "ok" : done.error().c_str());
    });
    panel.show();
    Controls u{panel.findChild<QLineEdit*>("name_edit"), panel.findChild<QLabel*>("name"),
         panel.findChild<QComboBox*>("type_edit"), panel.findChild<QToolButton*>("add"),
         panel.findChild<QPushButton*>("remove"), panel.findChild<QPushButton*>("apply"),
         panel.findChild<QPushButton*>("cancel"), panel.findChild<QTreeView*>("tree"), panel.findChild<QLabel*>("error")};
    check(u.name_edit && u.name && u.type_edit && u.add && u.remove && u.apply && u.cancel && u.tree && u.error,
          "all edit controls found");
    shot(&panel, "01_no_target.png");
    state(u, "no target");

    std::printf("== select app\n");
    select("app");
    QApplication::processEvents();
    state(u, "app selected");
    dump(u.tree->model());
    check(u.name_edit->isEnabled() && u.name_edit->isVisible(), "name editable");
    check(u.type_edit->isEnabled() && u.type_edit->isVisible(), "type editable");
    check(u.add->isEnabled(), "Add enabled");
    check(!u.remove->isEnabled(), "Remove disabled without selection");
    check(!u.apply->isEnabled() && !u.cancel->isEnabled(), "Apply/Cancel disabled without edits");
    shot(&panel, "02_app_selected.png");

    std::printf("== Add menu\n");
    QMenu* add_menu = u.add->menu();
    std::printf("  entries: %s\n", texts(add_menu).join(" | ").toStdString().c_str());
    QMenu* links = nullptr;
    for (auto* a : add_menu->actions()) if (a->menu()) links = a->menu();
    check(links != nullptr, "Links is a submenu");
    add_menu->popup(u.add->mapToGlobal(QPoint(0, u.add->height())));
    QApplication::processEvents();
    add_menu->grab().save(QString::fromStdString(out + "/03_add_menu.png"));
    add_menu->hide();
    links->popup(QPoint(100, 100));
    QApplication::processEvents();
    std::printf("  links of app: %s\n", texts(links).join(" | ").toStdString().c_str());
    links->grab().save(QString::fromStdString(out + "/04_links_menu.png"));
    check(action(links, "core") && action(links, "util") && action(links, "Threads::Threads") &&
              action(links, "vcpkg package…") && !action(links, "app"), "links: core, util, Threads::Threads, vcpkg package…, not app");

    std::printf("== Links > core\n");
    action(links, "core")->trigger();
    links->hide();
    QApplication::processEvents();
    dump(u.tree->model());
    auto core = find(u.tree->model(), "core");
    check(core.isValid() && core.data(Qt::FontRole).toBool(), "core link added, bold");
    state(u, "after link core");
    check(u.apply->isEnabled() && u.cancel->isEnabled(), "Apply/Cancel enabled with a pending edit");
    shot(&panel, "05_link_core.png");

    std::printf("== Visibility editor on core -> PUBLIC\n");
    auto vis = core.siblingAtColumn(1);
    u.tree->setCurrentIndex(vis);
    u.tree->edit(vis);
    QApplication::processEvents();
    QComboBox* combo = nullptr;
    for (auto* c : u.tree->viewport()->findChildren<QComboBox*>()) if (c->isVisible()) combo = c;
    check(combo != nullptr, "visibility editor is a combo box");
    if (combo) {
        QStringList items;
        for (int i = 0; i < combo->count(); ++i) items << combo->itemText(i);
        std::printf("  choices: %s current=%s\n", items.join(",").toStdString().c_str(), combo->currentText().toStdString().c_str());
        shot(&panel, "06_vis_editor.png");
        combo->setCurrentIndex(combo->findText("PUBLIC"));
        commit(combo);
    }
    core = find(u.tree->model(), "core");
    check(core.siblingAtColumn(1).data().toString() == "PUBLIC", "core is PUBLIC");
    shot(&panel, "07_core_public.png");

    std::printf("== rename app -> app2 in the header\n");
    u.name_edit->setFocus();
    u.name_edit->selectAll();
    QTest::keyClicks(u.name_edit, "app2");
    QTest::keyClick(u.name_edit, Qt::Key_Return);
    QApplication::processEvents();
    state(u, "after rename");
    check(u.name_edit->text() == "app2", "header shows app2");
    check(session.pending().project.find_target("app2").has_value(), "pending has app2");
    shot(&panel, "08_renamed.png");

    std::printf("== rename refused: 'bad name'\n");
    u.name_edit->setFocus();
    u.name_edit->selectAll();
    QTest::keyClicks(u.name_edit, "bad name");
    QTest::keyClick(u.name_edit, Qt::Key_Return);
    QApplication::processEvents();
    state(u, "after bad rename");
    check(u.name_edit->text() == "app2" && !u.error->text().isEmpty(), "bad name refused, error shown, name restored");
    shot(&panel, "09_bad_rename.png");

    std::printf("== add Include directories / Compile definitions / Compile options / Compile features\n");
    const char* cats[] = {"Include directories", "Compile definitions", "Compile options", "Compile features"};
    const char* vals[] = {"include", "USE_CORE=1", "-Wall", "cxx_std_23"};
    for (int i = 0; i < 4; ++i) {
        auto* a = action(add_menu, cats[i]);
        check(a != nullptr, cats[i]);
        if (!a) continue;
        a->trigger();
        auto* e = open_editor(u.tree);
        std::printf("  %s: editor open=%d text='%s' error='%s'\n", cats[i], e != nullptr,
                    e ? e->text().toStdString().c_str() : "", u.error->text().toStdString().c_str());
        check(e != nullptr, "an editor is open on the new empty value");
        if (i == 0) shot(&panel, "10_empty_value_editor.png");
        if (e) { e->setText(vals[i]); commit(e); }
        check(find(u.tree->model(), vals[i]).isValid(), vals[i]);
    }
    dump(u.tree->model());
    shot(&panel, "11_values_added.png");

    std::printf("== Sources… (file dialog)\n");
    QString dialog_dir;
    QTimer::singleShot(300, [&] {
        auto* d = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!d) { std::printf("  no file dialog\n"); if (auto* w = QApplication::activeModalWidget()) w->close(); return; }
        dialog_dir = d->directory().absolutePath();
        d->resize(700, 450);
        auto* le = d->findChild<QLineEdit*>("fileNameEdit");
        if (le) le->setText("extra.cpp");
        QApplication::processEvents();
        d->grab().save(QString::fromStdString(out + "/12_source_dialog.png"));
        static_cast<QDialog*>(d)->accept();
    });
    action(add_menu, "Sources…")->trigger();
    QApplication::processEvents();
    std::printf("  dialog dir=%s\n", dialog_dir.toStdString().c_str());
    check(dialog_dir.endsWith("/app"), "file dialog opens in the target's directory");
    check(find(u.tree->model(), "extra.cpp").isValid(), "typed source extra.cpp added");
    shot(&panel, "13_source_added.png");

    std::printf("== Remove: select -Wall and USE_CORE=1 on app\n");
    auto* sm = u.tree->selectionModel();
    if (!sm) { std::printf("no selection model\n"); return 3; }
    sm->clearSelection();
    for (auto t : {QString("-Wall"), QString("USE_CORE=1")})
        sm->select(find(u.tree->model(), t), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QApplication::processEvents();
    state(u, "selection");
    check(u.remove->isEnabled(), "Remove enabled with unlocked selection");
    shot(&panel, "14_selection.png");
    QTest::mouseClick(u.remove, Qt::LeftButton);
    QApplication::processEvents();
    check(!find(u.tree->model(), "-Wall").isValid() && !find(u.tree->model(), "USE_CORE=1").isValid(), "removed");
    dump(u.tree->model());
    shot(&panel, "15_after_remove.png");

    std::printf("== Remove on util: locked APP_MODE=1 alone, then with util.cpp\n");
    select("util");
    sm = u.tree->selectionModel();
    dump(u.tree->model());
    sm->clearSelection();
    sm->select(find(u.tree->model(), "APP_MODE=1"), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QApplication::processEvents();
    state(u, "locked only");
    check(!u.remove->isEnabled(), "Remove disabled with only a locked row selected");
    shot(&panel, "15b_locked_selected.png");
    sm->select(find(u.tree->model(), "Threads::Threads"), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QApplication::processEvents();
    check(u.remove->isEnabled(), "Remove enabled with locked + unlocked selection");
    QTest::mouseClick(u.remove, Qt::LeftButton);
    QApplication::processEvents();
    check(find(u.tree->model(), "APP_MODE=1").isValid() && !find(u.tree->model(), "Threads::Threads").isValid(),
          "locked value kept, unlocked removed");
    dump(u.tree->model());
    shot(&panel, "15c_util_after_remove.png");

    std::printf("== retype util -> Shared library (header combo)\n");
    state(u, "util selected");
    {
        int idx = u.type_edit->findText("Shared library");
        std::printf("  type items: ");
        for (int i = 0; i < u.type_edit->count(); ++i) std::printf("%s; ", u.type_edit->itemText(i).toStdString().c_str());
        std::printf("\n");
        u.type_edit->setFocus();
        while (u.type_edit->currentIndex() < idx) QTest::keyClick(u.type_edit, Qt::Key_Down);
        QApplication::processEvents();
    }
    state(u, "util retyped");
    check(session.pending().project.find_target("util")->type == TargetType::SharedLibrary, "util is shared in pending");
    shot(&panel, "16_util_shared.png");

    std::printf("== Apply\n");
    std::string before_app = slurp(work + "/app/CMakeLists.txt");
    QTest::mouseClick(u.apply, Qt::LeftButton);
    QApplication::processEvents();
    std::printf("---- app/CMakeLists.txt after Apply\n%s----\n", slurp(work + "/app/CMakeLists.txt").c_str());
    std::printf("---- util/CMakeLists.txt after Apply\n%s----\n", slurp(work + "/util/CMakeLists.txt").c_str());
    check(apply_error.empty(), "Apply ok, reconfigure ok");
    check(std::ifstream(work + "/app/extra.cpp").good(), "extra.cpp created");
    state(u, "after apply (util)");
    check(!u.apply->isEnabled() && !u.cancel->isEnabled(), "Apply/Cancel disabled after Apply");
    shot(&panel, "17_after_apply_util.png");
    select("app2");
    QApplication::processEvents();
    state(u, "after apply, select app node (now app2)");
    dump(u.tree->model());
    shot(&panel, "18_after_apply_app.png");

    std::printf("== Undo of Apply (stack.undo, what Ctrl+Z does)\n");
    stack.undo();
    QApplication::processEvents();
    check(slurp(work + "/app/CMakeLists.txt") == before_app, "app/CMakeLists.txt back to original");
    check(!std::ifstream(work + "/app/extra.cpp").good(), "extra.cpp deleted");
    state(u, "after undo apply");
    shot(&panel, "19_after_undo_apply.png");
    stack.redo();
    QApplication::processEvents();

    std::printf("== Cancel: link Threads::Threads to core, then Cancel\n");
    select("core");
    QApplication::processEvents();
    links->popup(QPoint(100, 100));
    QApplication::processEvents();
    std::printf("  links of core: %s\n", texts(links).join(" | ").toStdString().c_str());
    check(action(links, "app2") != nullptr, "renamed app2 offered");
    action(links, "Threads::Threads")->trigger();
    links->hide();
    QApplication::processEvents();
    check(find(u.tree->model(), "Threads::Threads").isValid(), "Threads::Threads linked to core");
    state(u, "before cancel");
    QTest::mouseClick(u.cancel, Qt::LeftButton);
    QApplication::processEvents();
    check(!find(u.tree->model(), "Threads::Threads").isValid(), "Cancel removed the link");
    state(u, "after cancel");
    check(!u.apply->isEnabled() && !u.cancel->isEnabled(), "Apply/Cancel disabled after Cancel");
    shot(&panel, "20_after_cancel.png");

    std::printf("== Links > vcpkg package… on core\n");
    links->popup(QPoint(100, 100));
    QApplication::processEvents();
    bool dialog_seen = false;
    QTimer::singleShot(300, [&] {
        auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!d) { std::printf("  no dialog\n"); return; }
        dialog_seen = true;
        auto edits = d->findChildren<QLineEdit*>();
        std::printf("  dialog '%s' with %d line edits\n", d->windowTitle().toStdString().c_str(), int(edits.size()));
        if (!edits.isEmpty()) { edits[0]->setFocus(); QTest::keyClicks(edits[0], "nlohmann-json"); }
        QApplication::processEvents();
        for (auto* e : edits) std::printf("    field %s='%s'\n", e->objectName().toStdString().c_str(), e->text().toStdString().c_str());
        d->grab().save(QString::fromStdString(out + "/21_vcpkg_dialog.png"));
        d->accept();
    });
    action(links, "vcpkg package…")->trigger();
    links->hide();
    QApplication::processEvents();
    check(dialog_seen, "link package dialog opened");
    check(find(u.tree->model(), "nlohmann_json::nlohmann_json").isValid(), "imported target linked");
    dump(u.tree->model());
    shot(&panel, "22_vcpkg_linked.png");
    QTest::mouseClick(u.apply, Qt::LeftButton);
    QApplication::processEvents();
    std::printf("---- vcpkg.json\n%s---- CMakeLists.txt\n%s---- core/CMakeLists.txt\n%s----\n",
                slurp(work + "/vcpkg.json").c_str(), slurp(work + "/CMakeLists.txt").c_str(),
                slurp(work + "/core/CMakeLists.txt").c_str());
    std::printf("  apply error (expected: no nlohmann_json package here): %s\n", apply_error.c_str());
    state(u, "after vcpkg apply");
    shot(&panel, "23_after_vcpkg_apply.png");
    stack.undo();
    QApplication::processEvents();
    check(slurp(work + "/vcpkg.json").find("nlohmann") == std::string::npos, "undo removes the port again");

    std::printf("== read-only\n");
    select("app");
    QApplication::processEvents();
    panel.set_read_only(true);
    QApplication::processEvents();
    state(u, "read-only");
    check(!u.name_edit->isEnabled() && !u.type_edit->isEnabled() && !u.add->isEnabled() && !u.remove->isEnabled() &&
              !u.apply->isEnabled() && !u.cancel->isEnabled(), "no edit control enabled");
    auto v = find(u.tree->model(), "main.cpp");
    u.tree->edit(v);
    check(open_editor(u.tree) == nullptr, "no cell editor in read-only");
    shot(&panel, "24_read_only.png");
    std::printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
