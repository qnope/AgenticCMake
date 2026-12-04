// Real test of T8: drives VariablesModel and VariablesPanel through their public interface.
#include <cstdio>
#include <QApplication>
#include <QAbstractItemView>
#include <QPushButton>
#include <QTableView>
#include <QTest>
#include <QLineEdit>
#include "gui/variables_panel.h"
#include "model/variables_model.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::model::VariablesModel;
using agentic_cmake::gui::VariablesPanel;

static std::vector<CacheEntry> entries() {
    return {{.name = "BUILD_TESTS", .type = "BOOL", .value = "ON", .help = "Build tests"},
            {.name = "INSTALL_PREFIX_NAME", .type = "STRING", .value = "hello", .help = "A string"},
            {.name = "SOME_PATH", .type = "PATH", .value = "/usr", .help = "A path"}};
}

static void dump_flags(const VariablesModel& m, const char* label) {
    for (int r = 0; r < m.rowCount(); ++r) {
        auto f = m.flags(m.index(r, VariablesModel::ValueColumn));
        std::printf("%s row %d %s: editable=%d checkable=%d enabled=%d selectable=%d\n", label, r,
                    m.index(r, 0).data().toString().toUtf8().constData(), bool(f & Qt::ItemIsEditable),
                    bool(f & Qt::ItemIsUserCheckable), bool(f & Qt::ItemIsEnabled), bool(f & Qt::ItemIsSelectable));
    }
}

static void a1() {
    std::puts("== A1 model ==");
    VariablesModel m(entries());
    dump_flags(m, "editable ");
    m.set_read_only(true);
    std::printf("is_read_only=%d\n", m.is_read_only());
    dump_flags(m, "read-only");
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < m.rowCount(); ++r) {
            auto f = m.flags(m.index(r, c));
            if (f & (Qt::ItemIsEditable | Qt::ItemIsUserCheckable)) std::printf("FAIL cell %d,%d editable/checkable\n", r, c);
        }
    bool b = m.setData(m.index(0, 1), Qt::Unchecked, Qt::CheckStateRole);
    bool s = m.setData(m.index(1, 1), QString("changed"), Qt::EditRole);
    std::printf("read-only setData bool=%d string=%d has_changes=%d bool_value=%s string_value=%s\n", b, s,
                m.has_changes(), m.index(0, 1).data(Qt::CheckStateRole).toInt() == Qt::Checked ? "Checked" : "Unchecked",
                m.index(1, 1).data().toString().toUtf8().constData());
    m.set_read_only(false);
    dump_flags(m, "back     ");
    b = m.setData(m.index(0, 1), Qt::Unchecked, Qt::CheckStateRole);
    s = m.setData(m.index(1, 1), QString("changed"), Qt::EditRole);
    std::printf("back setData bool=%d string=%d has_changes=%d changes=%zu\n", b, s, m.has_changes(), m.changes().size());
    // Pending changes, then read-only: what remains?
    m.set_read_only(true);
    std::printf("read-only with pending changes: has_changes=%d setData=%d\n", m.has_changes(),
                m.setData(m.index(2, 1), QString("/opt"), Qt::EditRole));
}

static void report(VariablesPanel& p, const char* label) {
    auto* conf = p.findChild<QPushButton*>("configure");
    auto* cancel = p.findChild<QPushButton*>("cancel");
    auto* table = p.findChild<QTableView*>("table");
    auto* m = static_cast<VariablesModel*>(table->model());
    std::printf("%s: configure '%s' hidden=%d visible=%d enabled=%d; cancel '%s' hidden=%d visible=%d enabled=%d; model read_only=%d\n",
                label, conf->text().toUtf8().constData(), conf->isHidden(), conf->isVisible(), conf->isEnabled(),
                cancel->text().toUtf8().constData(), cancel->isHidden(), cancel->isVisible(), cancel->isEnabled(), m->is_read_only());
}

static bool editor_open(QTableView* t) {
    for (auto* e : t->viewport()->findChildren<QWidget*>()) if (e->isVisible()) return true;
    return false;
}

static void try_edit(VariablesPanel& p, const char* label) {
    auto* table = p.findChild<QTableView*>("table");
    auto* m = static_cast<VariablesModel*>(table->model());
    // Click the BOOL checkbox, double-click the STRING value like a user.
    QRect r0 = table->visualRect(m->index(0, 1));
    QPoint check(r0.left() + 10, r0.center().y());
    QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, check);
    QRect r1 = table->visualRect(m->index(1, 1));
    QTest::mouseDClick(table->viewport(), Qt::LeftButton, {}, r1.center());
    QApplication::processEvents();
    std::printf("%s: after click+dclick: bool=%s editor_open=%d has_changes=%d\n", label,
                m->index(0, 1).data(Qt::CheckStateRole).toInt() == Qt::Checked ? "Checked" : "Unchecked",
                editor_open(table), m->has_changes());
    table->edit(m->index(2, 1));
    QApplication::processEvents();
    std::printf("%s: after edit() on PATH value: editor_open=%d\n", label, editor_open(table));
    p.grab().save(QString("panel_edit_attempt_%1.png").arg(m->is_read_only() ? "read_only" : "back"));
    if (editor_open(table)) {
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QApplication::processEvents();
    }
}

static void a2() {
    std::puts("== A2 panel ==");
    VariablesPanel p;
    p.resize(600, 260);
    p.show_entries(entries());
    p.show();
    QTest::qWait(50);
    report(p, "normal   ");
    p.grab().save("panel_normal.png");
    p.set_read_only(true);
    QTest::qWait(50);
    report(p, "read-only");
    p.grab().save("panel_read_only.png");
    try_edit(p, "read-only");
    p.grab().save("panel_read_only_after_clicks.png");
    p.set_read_only(false);
    QTest::qWait(50);
    report(p, "back     ");
    p.grab().save("panel_back.png");
    try_edit(p, "back     ");
    report(p, "back+edit");
    p.grab().save("panel_back_after_clicks.png");
    // Read-only set before show (hidden panel), then shown
    VariablesPanel q;
    q.resize(600, 260);
    q.set_read_only(true);
    q.show_entries(entries());
    q.show();
    QTest::qWait(50);
    report(q, "ro-before-entries");
    q.grab().save("panel_read_only_set_before_entries.png");
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    a1();
    a2();
    return 0;
}
