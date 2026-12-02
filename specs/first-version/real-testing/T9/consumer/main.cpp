#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QTableView>
#include <QHeaderView>
#include <cstdio>
import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.gui.variables_panel;
using namespace agentic_cmake;
static void dump(QTableView* t, const char* tag, const QString& shot, QWidget* w) {
    auto* m = t->model();
    std::printf("== %s: %d rows\n", tag, m->rowCount());
    for (int r = 0; r < m->rowCount(); ++r) {
        QStringList cells;
        for (int c = 0; c < 3; ++c) cells << m->index(r, c).data().toString();
        std::printf("  %s\n", qPrintable(cells.join(" | ")));
    }
    auto px = w->grab(); std::printf("grab %dx%d saved=%d\n", px.width(), px.height(), px.save(QString(shot).replace(".png", ".ppm"), "PPM"));
}
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    auto entries = cmake::read_cmake_cache(argv[1]);
    if (!entries) { std::printf("read error: %s\n", entries.error().c_str()); return 1; }
    gui::VariablesPanel panel;
    panel.resize(900, 700);
    panel.show_entries(*entries);
    panel.show();
    app.processEvents();
    auto* t = panel.findChild<QTableView*>("table");
    auto* f = panel.findChild<QLineEdit*>("filter");
    auto* a = panel.findChild<QCheckBox*>("advanced");
    auto* m = t->model();
    std::printf("headers: %s | %s | %s\n", qPrintable(m->headerData(0,Qt::Horizontal).toString()),
        qPrintable(m->headerData(1,Qt::Horizontal).toString()), qPrintable(m->headerData(2,Qt::Horizontal).toString()));
    std::printf("advanced checked by default: %d, placeholder: %s\n", a->isChecked(), qPrintable(f->placeholderText()));
    dump(t, "default", argv[2] + QString("/1_default.png"), &panel);
    for (int c = 0; c < 3; ++c) std::printf("tooltip row0 col%d: %s\n", c, qPrintable(m->index(0,c).data(Qt::ToolTipRole).toString()));
    int editable = 0;
    for (int r = 0; r < m->rowCount(); ++r) for (int c = 0; c < 3; ++c) if (m->flags(m->index(r,c)) & Qt::ItemIsEditable) ++editable;
    t->edit(m->index(0,1)); app.processEvents();
    std::printf("editable cells: %d, editor open after edit(): %d\n", editable, QApplication::focusWidget() && QApplication::focusWidget()->inherits("QLineEdit") && QApplication::focusWidget() != f);
    f->setText("cxx"); app.processEvents();
    dump(t, "filter cxx", argv[2] + QString("/2_filter_cxx.png"), &panel);
    a->setChecked(true); app.processEvents();
    dump(t, "filter cxx + advanced", argv[2] + QString("/3_cxx_advanced.png"), &panel);
    f->setText("BUILD"); app.processEvents();
    dump(t, "filter BUILD + advanced", argv[2] + QString("/4_BUILD_advanced.png"), &panel);
    f->clear(); app.processEvents();
    dump(t, "no filter + advanced", argv[2] + QString("/5_all_advanced.png"), &panel);
    return 0;
}
