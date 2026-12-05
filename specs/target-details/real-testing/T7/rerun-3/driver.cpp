// Real-test driver for T7: drives a real MainWindow with QTest mouse clicks.
// usage: driver <outdir> <step>...   steps:
//   cmake:<src>:<build>  ro:<path>  wait:<ms>  click:<target>  clickdir:<row>  graph:<target>
//   dbl:<link value>  theme:dark|light|hc  shot:<name>  info  hideext / showext
#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QTabBar>
#include <QTest>
#include <QTreeView>
#include <QAction>
#include <QCheckBox>
#include <cstdio>
#include <QMessageBox>
#include <QStatusBar>
#include <QSettings>
#include <functional>
#include "gui/dependency_graph_panel.h"
#include "gui/dependency_graph_scene.h"
#include "gui/main_window.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/cmake_file_view.h"
using namespace agentic_cmake;
static QString out;
static int changes = 0;
static int graph_sel_changes = 0;
static void wait(int ms) { QElapsedTimer t; t.start(); while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 50); }
static QModelIndex find_text(QAbstractItemModel* m, const QString& text, QModelIndex p = {}) {
    for (int r = 0; m && r < m->rowCount(p); ++r) {
        auto i = m->index(r, 0, p);
        if (i.data().toString() == text) return i;
        if (auto f = find_text(m, text, i); f.isValid()) return f;
    }
    return {};
}
static void dump(QAbstractItemModel* m, QModelIndex p = {}, int depth = 0) {
    for (int r = 0; m && r < m->rowCount(p); ++r) {
        auto i = m->index(r, 0, p);
        std::printf("    %*s%s | %s | role=%s\n", depth * 2, "", qPrintable(i.data().toString()),
                    qPrintable(i.siblingAtColumn(1).data().toString()), qPrintable(i.data(Qt::UserRole).toString()));
        dump(m, i, depth + 1);
    }
}
static void info(gui::MainWindow& w) {
    auto& p = w.target_panel();
    auto* stack = p.findChild<QWidget*>("pages");
    auto* page = static_cast<QWidget*>(stack->property("currentIndex").toInt() == 0 ? p.findChild<QWidget*>("empty_page") : p.findChild<QWidget*>("target_page"));
    std::printf("  panel page=%s\n", qPrintable(page->objectName()));
    for (auto n : {"no_target", "name", "type", "definition", "mention"}) {
        auto* l = p.findChild<QLabel*>(n);
        std::printf("   %s='%s' visible=%d\n", n, qPrintable(l->text()), int(l->isVisibleTo(&p)));
    }
    auto& sel = w.tree_panel().selection_model();
    std::printf("  current='%s' graphSelected=", qPrintable(sel.currentIndex().data().toString()));
    for (auto* it : w.graph_panel().scene().selectedItems()) std::printf("%s ", w.graph_panel().scene().name_of(it).c_str());
    auto* tv = w.tree_panel().findChild<QTreeView*>("tree");
    std::printf(" treeCurrent='%s'\n", qPrintable(tv->currentIndex().data().toString()));
    if (page->objectName() == "target_page") dump(p.findChild<QTreeView*>("tree")->model());
}
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("AgenticCMakeRealTest");
    out = argv[1];
    gui::MainWindow w; w.apply_palette(gui::startup_palette(QSettings{})); w.resize(1600, 1000); w.show(); wait(300);
    auto* target_dock = w.findChild<QDockWidget*>("target_dock");
    std::printf("target dock title='%s' tabified with:", qPrintable(target_dock->windowTitle()));
    for (auto* d : w.tabifiedDockWidgets(target_dock)) std::printf(" '%s'", qPrintable(d->windowTitle()));
    std::printf("\n");
    for (int a = 2; a < argc; ++a) {
        QString s = argv[a]; auto cmd = s.section(':', 0, 0); auto arg = s.section(':', 1);
        std::printf("> %s\n", qPrintable(s)); std::fflush(stdout);
        if (cmd == "cmake") w.open_project(arg.section(':', 0, 0).toStdString(), std::filesystem::path(arg.section(':', 1).toStdString()));
        else if (cmd == "ro") w.open_read_only(arg);
        else if (cmd == "wait") wait(arg.toInt());
        else if (cmd == "shot") { w.grab().save(out + "/" + arg + ".png"); }
        else if (cmd == "info") info(w);
        else if (cmd == "watch") { changes = 0; graph_sel_changes = 0;
            QObject::connect(&w.tree_panel().selection_model(), &QItemSelectionModel::currentChanged, [](const QModelIndex& c){ ++changes; std::printf("  [currentChanged -> '%s']\n", qPrintable(c.data().toString())); });
            QObject::connect(&w.graph_panel().scene(), &QGraphicsScene::selectionChanged, []{ ++graph_sel_changes; }); }
        else if (cmd == "count") { std::printf("  currentChanged count=%d graphSelectionChanged=%d\n", changes, graph_sel_changes); changes = 0; graph_sel_changes = 0; }
        else if (cmd == "shotview") { w.file_view().grab().save(out + "/" + arg + ".png"); }
        else if (cmd == "shotpanel") { w.target_panel().grab().save(out + "/" + arg + ".png"); }
        else if (cmd == "tops") {
            std::printf("  title='%s' status='%s'\n", qPrintable(w.windowTitle()), qPrintable(w.statusBar()->currentMessage()));
            for (auto* tl : QApplication::topLevelWidgets()) if (tl != &w && tl->isVisible()) {
                std::printf("  top %s\n", tl->metaObject()->className());
                if (auto* mb = qobject_cast<QMessageBox*>(tl)) { std::printf("   msg='%s' detail='%s'\n", qPrintable(mb->text()), qPrintable(mb->informativeText())); mb->grab().save(out + "/msgbox.png"); mb->accept(); } } }
        else if (cmd == "raise") { target_dock->raise(); wait(100); }
        else if (cmd == "theme") {
            auto* act = w.findChild<QAction*>(arg == "hc" ? "action_theme_high_contrast" : "action_theme_" + arg);
            act->trigger(); wait(300);
        } else if (cmd == "click" || cmd == "clickdir") {
            auto* tv = w.tree_panel().findChild<QTreeView*>("tree");
            QModelIndex i = cmd == "click" ? find_text(tv->model(), arg) : tv->model()->index(arg.toInt(), 0);
            if (!i.isValid()) { std::printf("  NOT FOUND in tree\n"); continue; }
            tv->scrollTo(i); wait(100);
            QTest::mouseClick(tv->viewport(), Qt::LeftButton, {}, tv->visualRect(i).center()); wait(400);
        } else if (cmd == "graph") {
            auto* view = w.graph_panel().view(); auto* node = w.graph_panel().scene().node(arg.toStdString());
            if (!node) { std::printf("  no node\n"); continue; }
            auto pt = view->mapFromScene(node->sceneBoundingRect().center());
            std::printf("  node at view %d,%d (view %dx%d)\n", pt.x(), pt.y(), view->viewport()->width(), view->viewport()->height());
            QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, pt); wait(400);
        } else if (cmd == "dbl") {
            auto* tv = w.target_panel().findChild<QTreeView*>("tree");
            auto i = find_text(tv->model(), arg);
            if (!i.isValid()) { std::printf("  NOT FOUND in panel\n"); continue; }
            tv->scrollTo(i); wait(100);
            auto c = tv->visualRect(i).center();
            QTest::mouseClick(tv->viewport(), Qt::LeftButton, {}, c);
            QTest::mouseDClick(tv->viewport(), Qt::LeftButton, {}, c); wait(400);
        } else if (cmd == "ext") {
            auto* cb = w.graph_panel().findChild<QCheckBox*>(); if (cb) { cb->click(); wait(300); std::printf("  checkbox '%s' now %d\n", qPrintable(cb->text()), cb->isChecked()); }
        }
    }
    return 0;
}
