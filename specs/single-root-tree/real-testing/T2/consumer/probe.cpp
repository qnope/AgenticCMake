#include <QApplication>
#include <QTimer>
#include <QTreeView>
#include <QAbstractItemModel>
#include <cstdio>
import agentic_cmake.gui.main_window;
void dump(const QAbstractItemModel* m, QModelIndex p, int d) {
    for (int r = 0; r < m->rowCount(p); ++r) { auto i = m->index(r, 0, p);
        std::printf("%*s%s\n", d * 2, "", m->data(i).toString().toStdString().c_str()); dump(m, i, d + 1); }
}
int main(int c, char** v) {
    QApplication app(c, v);
    agentic_cmake::gui::MainWindow w; w.resize(1200, 800); w.show();
    w.open_project(v[1], std::nullopt);
    QTimer::singleShot(8000, [&] {
        auto* t = w.tree_panel().findChild<QTreeView*>();
        std::printf("top rows: %d\n", t->model()->rowCount({})); dump(t->model(), {}, 0);
        w.tree_panel().select_target(v[2]);
        std::printf("selected: %s\n", t->currentIndex().data().toString().toStdString().c_str());
        w.tree_panel().select_target(v[2]); app.processEvents(); { auto px = w.grab(); px.save(QString::fromLocal8Bit(v[3])); } w.tree_panel().select_target("missing");
        std::printf("after missing: %s\n", t->currentIndex().data().toString().toStdString().c_str());
        t->expandAll(); app.processEvents();
        { auto px = w.grab(); std::printf("grab %dx%d save=%d\n", px.width(), px.height(), (int)px.save(QString::fromLocal8Bit(v[3]), "BMP")); } app.quit(); });
    return app.exec();
}
