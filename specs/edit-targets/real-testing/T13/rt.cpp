// Real test of T13: reads proj/ with the static reader, builds an EditSession, shows a QTreeView on
// TargetDetailsModel(session, "app") offscreen, edits cells through setData and through the view's editor,
// and saves screenshots. usage: rt <proj folder> <out folder>
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <QTreeView>
#include <cstdio>
#include <string>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/project_edits.h"
#include "model/target_details_model.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "[ok]  " : "[FAIL]", what);
    if (!ok) ++failures;
}

// Renders Qt::FontRole == true as bold, like the gui delegates of the project do.
struct BoldDelegate : QStyledItemDelegate {
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override {
        QStyledItemDelegate::initStyleOption(option, index);
        option->font.setBold(index.data(Qt::FontRole).toBool());
    }
};

static void dump(QAbstractItemModel* m, const QModelIndex& parent = {}, int depth = 0) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        auto v = m->index(r, 0, parent), s = m->index(r, 1, parent);
        std::printf("%*s%-22s | vis=%-10s | edit(value)=%d edit(vis)=%d bold=%d choices=[%s] tip=\"%s\"\n", depth * 2, "",
                    v.data().toString().toStdString().c_str(), s.data().toString().toStdString().c_str(),
                    bool(m->flags(v) & Qt::ItemIsEditable), bool(m->flags(s) & Qt::ItemIsEditable),
                    v.data(Qt::FontRole).toBool(),
                    s.data(TargetDetailsModel::ChoicesRole).toStringList().join(",").toStdString().c_str(),
                    v.data(Qt::ToolTipRole).toString().toStdString().c_str());
        dump(m, v, depth + 1);
    }
}

static QModelIndex find(QAbstractItemModel* m, const QString& text, const QModelIndex& parent = {}) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        auto i = m->index(r, 0, parent);
        if (i.data().toString() == text) return i;
        if (auto c = find(m, text, i); c.isValid()) return c;
    }
    return {};
}

static bool all_expanded(QTreeView& v, const QModelIndex& p = {}) {
    auto* m = v.model();
    for (int r = 0; r < m->rowCount(p); ++r) {
        auto i = m->index(r, 0, p);
        if (m->rowCount(i) > 0 && (!v.isExpanded(i) || !all_expanded(v, i))) return false;
    }
    return true;
}
static bool row_visible(QTreeView& v, const QModelIndex& i) {
    auto r = v.visualRect(i);
    return i.isValid() && r.isValid() && v.viewport()->rect().intersects(r);
}

static std::string out;
static void shot(QWidget* w, const char* name) {
    QApplication::processEvents();
    w->grab().save(QString::fromStdString(out + "/" + name));
    std::printf("  screenshot %s\n", name);
}

static bool edit_in_view(QTreeView& view, const QModelIndex& index, const QString& text, const char* name) {
    view.setCurrentIndex(index);
    view.edit(index);
    QApplication::processEvents();
    auto* editor = view.viewport()->findChild<QLineEdit*>();
    if (!editor || !editor->isVisible()) return false;
    editor->selectAll();
    editor->insert(text);
    shot(&view, name);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(editor, &enter);
    QApplication::processEvents();
    return true;
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    out = argv[2];
    auto read = loader::read_project_statically(loader::local_file_reader(argv[1]));
    if (!read) { std::printf("read failed: %s\n", read.error().c_str()); return 2; }
    CommandStack stack;
    EditSession session{stack, PendingProject{.source_folder = argv[1], .project = read->project}};
    TargetDetailsModel model{session, "app"};
    QTreeView view;
    view.setItemDelegate(new BoldDelegate(&view));
    view.setModel(&model);
    view.resize(620, 420);
    view.setColumnWidth(0, 330);
    view.show();
    view.expandAll();
    std::printf("== initial rows of app\n");
    dump(&model);
    shot(&view, "1_initial.png");

    std::printf("== A1: Visibility of core -> PUBLIC through setData\n");
    auto core = find(&model, "core");
    bool ok = model.setData(core.siblingAtColumn(1), "PUBLIC");
    view.expandAll();
    check(ok, "setData returns true");
    check(stack.can_undo(), "command pushed");
    std::printf("  undo_text=\"%s\"\n", stack.undo_text().c_str());
    core = find(&model, "core");
    check(core.siblingAtColumn(1).data().toString() == "PUBLIC", "core shows PUBLIC");
    check(core.data(Qt::FontRole).toBool(), "core row bold");
    auto defs = find(&model, "APP_MODE=1");
    check(defs.isValid() && !(model.flags(defs) & Qt::ItemIsEditable) &&
              !(model.flags(defs.siblingAtColumn(1)) & Qt::ItemIsEditable), "${DEFS} not editable");
    check(defs.data(Qt::ToolTipRole).toString().contains("variable"), "${DEFS} tooltip says variable");
    check(!model.setData(defs, "X=1"), "setData on ${DEFS} refused");
    shot(&view, "2_core_public_bold.png");

    std::printf("== bad visibility values\n");
    check(!model.setData(core.siblingAtColumn(1), "FOO"), "FOO refused");
    check(!model.setData(core.siblingAtColumn(1), ""), "empty refused");

    std::printf("== edit Value through the view editor: include -> include2\n");
    auto inc = find(&model, "include");
    check(edit_in_view(view, inc, "include2", "3_editor_open.png"), "editor opened on value cell");
    shot(&view, "4a_right_after_view_edit_no_expand.png");
    std::printf("  right after edit: current valid=%d, top rows expanded=%d\n", view.currentIndex().isValid(),
                view.isExpanded(model.index(0, 0)));
    check(all_expanded(view), "tree still fully expanded after view edit (no expandAll)");
    check(row_visible(view, find(&model, "include2")), "include2 row visible after view edit");
    check(find(&model, "include2").data(Qt::FontRole).toBool(), "include2 bold right after view edit");
    check(view.currentIndex().isValid() && view.currentIndex().data().toString() == "include2", "current index kept on edited row");
    std::printf("== edit through another model on the same session: headers -> INTERFACE\n");
    {
        TargetDetailsModel other{session, "app"};
        auto h = find(&other, "headers");
        check(other.setData(h.siblingAtColumn(1), "INTERFACE"), "other model setData accepted");
        QApplication::processEvents();
        check(all_expanded(view), "view tree still expanded after edit through other model");
        auto hv = find(&model, "headers");
        check(row_visible(view, hv), "headers row visible in view");
        check(hv.siblingAtColumn(1).data().toString() == "INTERFACE" && hv.data(Qt::FontRole).toBool(),
              "view model shows headers INTERFACE bold");
        shot(&view, "4b_after_other_model_edit_no_expand.png");
        std::printf("== undo/redo through the stack, no expandAll\n");
        stack.undo();
        QApplication::processEvents();
        check(all_expanded(view), "still expanded after undo");
        check(find(&model, "headers").siblingAtColumn(1).data().toString() == "PRIVATE", "undo restores PRIVATE");
        stack.redo();
        QApplication::processEvents();
        check(all_expanded(view), "still expanded after redo");
        shot(&view, "4c_after_undo_redo_no_expand.png");
    }
    view.expandAll();
    auto inc2 = find(&model, "include2");
    check(inc2.isValid() && inc2.data(Qt::FontRole).toBool(), "include2 shown bold");
    std::printf("  undo_text=\"%s\"\n", stack.undo_text().c_str());
    shot(&view, "4_after_view_edit.png");

    std::printf("== edit Visibility through the view editor: cxx_std_20 -> INTERFACE\n");
    auto feat = find(&model, "cxx_std_20");
    check(edit_in_view(view, feat.siblingAtColumn(1), "INTERFACE", "5_vis_editor.png"), "editor opened on vis cell");
    check(all_expanded(view), "tree still expanded after vis edit in view");
    check(row_visible(view, find(&model, "cxx_std_20")), "cxx_std_20 visible after vis edit");
    shot(&view, "5b_after_vis_edit_no_expand.png");
    view.expandAll();
    feat = find(&model, "cxx_std_20");
    check(feat.siblingAtColumn(1).data().toString() == "INTERFACE" && feat.data(Qt::FontRole).toBool(),
          "cxx_std_20 INTERFACE bold");

    std::printf("== locked rows: editor must not open\n");
    for (const char* t : {"APP_MODE=1", "FAST=1", "-Wextra"}) {
        auto i = find(&model, t);
        view.edit(i);
        QApplication::processEvents();
        auto* e = view.viewport()->findChild<QLineEdit*>();
        std::printf("  %s: editor visible=%d tooltip=\"%s\"\n", t, e && e->isVisible(),
                    i.data(Qt::ToolTipRole).toString().toStdString().c_str());
        check(!(e && e->isVisible()), "no editor on locked row");
        QToolTip::showText(view.viewport()->mapToGlobal(view.visualRect(i).center()), i.data(Qt::ToolTipRole).toString(),
                           view.viewport());
        QApplication::processEvents();
        for (auto* w : QApplication::topLevelWidgets())
            if (w->inherits("QTipLabel") && w->isVisible())
                w->grab().save(QString::fromStdString(out + "/6_tooltip_" + std::to_string(t[0] == 'A' ? 1 : t[0] == 'F' ? 2 : 3) + ".png"));
        QToolTip::hideText();
    }

    std::printf("== state after edits\n");
    dump(&model);
    std::printf("== undo all\n");
    while (stack.can_undo()) stack.undo();
    view.expandAll();
    dump(&model);
    core = find(&model, "core");
    check(core.siblingAtColumn(1).data().toString() == "PRIVATE" && !core.data(Qt::FontRole).toBool(),
          "undo gives PRIVATE, not bold");
    shot(&view, "7_after_undo.png");
    stack.redo();
    view.expandAll();
    check(find(&model, "core").data(Qt::FontRole).toBool(), "redo gives bold back");

    std::printf("== interface library headers\n");
    TargetDetailsModel hm{session, "headers"};
    dump(&hm);
    auto incdir = find(&hm, "inc");
    check(hm.data(incdir.siblingAtColumn(1), TargetDetailsModel::ChoicesRole).toStringList() == QStringList{"INTERFACE"},
          "choices only INTERFACE");
    check(!hm.setData(incdir.siblingAtColumn(1), "PUBLIC"), "PUBLIC refused on interface library");
    check(!hm.setData(incdir.siblingAtColumn(1), "PRIVATE"), "PRIVATE refused on interface library");
    check(hm.setData(incdir, "inc2"), "value edit accepted on interface library");
    QTreeView hv;
    hv.setItemDelegate(new BoldDelegate(&hv));
    hv.setModel(&hm);
    hv.resize(500, 200);
    hv.setColumnWidth(0, 250);
    hv.show();
    hv.expandAll();
    shot(&hv, "8_headers.png");

    std::printf("== read-only\n");
    model.set_read_only(true);
    bool any = false;
    std::function<void(const QModelIndex&)> walk = [&](const QModelIndex& p) {
        for (int r = 0; r < model.rowCount(p); ++r)
            for (int c = 0; c < 2; ++c) {
                auto i = model.index(r, c, p);
                any |= bool(model.flags(i) & Qt::ItemIsEditable);
                if (c == 0) walk(i);
            }
    };
    walk({});
    check(!any, "no editable cell in read-only");
    check(!model.setData(find(&model, "core").siblingAtColumn(1), "INTERFACE"), "setData refused in read-only");
    auto src = find(&model, "main.cpp");
    view.edit(src);
    QApplication::processEvents();
    auto* e = view.viewport()->findChild<QLineEdit*>();
    check(!(e && e->isVisible()), "no editor in read-only");
    shot(&view, "9_read_only.png");
    model.set_read_only(false);
    check(bool(model.flags(find(&model, "main.cpp")) & Qt::ItemIsEditable), "editable again after read-only off");

    std::printf("== external target m\n");
    TargetDetailsModel em{session, "m"};
    std::printf("  external m exists=%d external=%d rows=%d\n", bool(session.pending().project.find_target("m")),
                session.pending().project.find_target("m") ? session.pending().project.find_target("m")->external : -1,
                em.rowCount());
    check(em.rowCount() == 0, "external target has no row, so no editable cell");
    std::printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
