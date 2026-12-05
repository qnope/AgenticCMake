#include <QApplication>
#include <QTest>
#include <QTreeView>
#include <QGraphicsView>
#include <QGraphicsRectItem>
#include <QPlainTextEdit>
#include <QItemSelectionModel>
#include <QCheckBox>
#include <QScrollBar>
#include <QTextBlock>
#include <QDockWidget>
#include <cstdio>
#include "gui/main_window.h"
#include "gui/project_tree_panel.h"
#include "gui/dependency_graph_panel.h"
#include "gui/dependency_graph_scene.h"
#include "gui/cmake_file_view.h"

using namespace agentic_cmake::gui;
static int current_changes = 0, scene_changes = 0, text_changes = 0;
static QString outdir = "/tmp/realtest-T6";

static void settle() { for (int i = 0; i < 20; ++i) { QApplication::processEvents(); QTest::qWait(10); } }

static void report(MainWindow& w, const char* step) {
    settle();
    auto* tree = w.tree_panel().findChild<QTreeView*>("tree");
    auto& sel = w.tree_panel().selection_model();
    auto* edit = w.file_view().findChild<QPlainTextEdit*>("text_edit");
    auto sceneSel = w.graph_panel().scene().selectedItems();
    QStringList names;
    for (auto* it : sceneSel) names << QString::fromStdString(w.graph_panel().scene().name_of(it));
    QStringList hl;
    for (auto& s : edit->extraSelections()) hl << QString::number(s.cursor.blockNumber() + 1);
    auto* view = w.graph_panel().view();
    QString centered = "-";
    if (sceneSel.size() == 1) {
        QPoint p = view->mapFromScene(sceneSel.front()->sceneBoundingRect().center());
        QPoint c = view->viewport()->rect().center();
        centered = QString("node@(%1,%2) viewport-center(%3,%4)").arg(p.x()).arg(p.y()).arg(c.x()).arg(c.y());
    }
    QStringList treeSel;
    for (auto& i : tree->selectionModel()->selectedIndexes()) treeSel << i.data().toString();
    std::printf("[%s]\n  current=%s (target='%s') tree.view.current=%s tree.selected=[%s] same_model=%d\n  graph.selected=[%s] %s\n"
                "  file first line='%s' highlighted=[%s] firstVisible=%d\n  counts: currentChanged=%d sceneSelChanged=%d textChanged=%d\n",
                step, qPrintable(sel.currentIndex().data().toString()), target_name(sel.currentIndex()).c_str(),
                qPrintable(tree->currentIndex().data().toString()), qPrintable(treeSel.join(",")),
                tree->selectionModel() == &sel, qPrintable(names.join(",")), qPrintable(centered),
                qPrintable(edit->document()->firstBlock().text()), qPrintable(hl.join(",")),
                edit->cursorForPosition(QPoint(2, 2)).blockNumber() + 1,
                current_changes, scene_changes, text_changes);
    std::fflush(stdout);
    current_changes = scene_changes = text_changes = 0;
    w.grab().save(outdir + "/" + step + ".png");
}

static QModelIndex find_row(QAbstractItemModel* m, const QString& text, const QModelIndex& parent = {}) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        auto i = m->index(r, 0, parent);
        if (i.data().toString() == text) return i;
        if (auto f = find_row(m, text, i); f.isValid()) return f;
    }
    return {};
}

static QModelIndex find_target(QAbstractItemModel* m, const QString& text, const QModelIndex& parent = {}) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        auto i = m->index(r, 0, parent);
        if (QString::fromStdString(target_name(i)) == text) return i;
        if (auto f = find_target(m, text, i); f.isValid()) return f;
    }
    return {};
}
static void click_tree(MainWindow& w, const QString& text, bool target = false) {
    auto* tree = w.tree_panel().findChild<QTreeView*>("tree");
    auto idx = text == "<root>" ? tree->model()->index(0, 0) : target ? find_target(tree->model(), text) : find_row(tree->model(), text);
    if (!idx.isValid()) { std::printf("  !! row %s not found\n", qPrintable(text)); return; }
    tree->scrollTo(idx); settle();
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, {}, tree->visualRect(idx).center());
}

static void click_node(MainWindow& w, const std::string& name) {
    auto* node = w.graph_panel().scene().node(name);
    if (!node) { std::printf("  !! node %s not found\n", name.c_str()); return; }
    auto* view = w.graph_panel().view();
    view->ensureVisible(node); settle();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, view->mapFromScene(node->sceneBoundingRect().center()));
}

static void wait_loaded(MainWindow& w) {
    auto* tree = w.tree_panel().findChild<QTreeView*>("tree");
    for (int i = 0; i < 600 && (!tree->model() || tree->model()->rowCount() == 0); ++i) QTest::qWait(100);
    settle(); QTest::qWait(500);
}

static void hook(MainWindow& w) {
    QObject::connect(&w.tree_panel().selection_model(), &QItemSelectionModel::currentChanged, [] { ++current_changes; });
    QObject::connect(&w.graph_panel().scene(), &QGraphicsScene::selectionChanged, [] { ++scene_changes; });
    QObject::connect(w.file_view().findChild<QPlainTextEdit*>("text_edit"), &QPlainTextEdit::textChanged, [] { ++text_changes; });
}

static void scenario(MainWindow& w, const QString& prefix) {
    auto P = [&](const char* s) { return (prefix + s).toStdString(); };
    report(w, P("00_loaded").c_str());
    click_tree(w, "core", true); report(w, P("01_tree_click_target_core").c_str());
    w.graph_panel().view()->scale(4, 4); settle();
    click_tree(w, "demo_tool", true); report(w, P("02_zoomed_tree_click_target_demo_tool").c_str());
    click_tree(w, "top_iface", true); report(w, P("03_zoomed_tree_click_target_top_iface").c_str());
    click_node(w, "util"); report(w, P("04_zoomed_graph_click_util").c_str());
    click_tree(w, "util", true); report(w, P("05_zoomed_tree_click_current_util_again").c_str());
    w.graph_panel().view()->resetTransform(); settle();
    report(w, P("0_loaded").c_str());
    click_tree(w, "core"); report(w, P("1_tree_click_core").c_str());
    click_node(w, "util"); report(w, P("2_graph_click_util").c_str());
    click_tree(w, "app"); report(w, P("3_tree_click_dir_app").c_str());
    click_node(w, "demo_tool"); report(w, P("4_graph_click_demo_tool").c_str());
    click_tree(w, "demo_app"); report(w, P("5_tree_click_demo_app").c_str());
    auto* tree = w.tree_panel().findChild<QTreeView*>("tree");
    tree->setFocus(); QTest::keyClick(tree->viewport(), Qt::Key_Down); report(w, P("6_tree_key_down").c_str());
    click_node(w, "util"); click_node(w, "util"); report(w, P("7_graph_click_util_twice").c_str());
    // click on empty graph area
    auto* view = w.graph_panel().view();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, QPoint(3, 3)); report(w, P("8_graph_click_empty").c_str());
    click_tree(w, "<root>"); report(w, P("9_tree_click_root").c_str());
    click_tree(w, "top_iface"); report(w, P("10_tree_click_top_iface").c_str());
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("AgenticCMakeRealTest");
    QApplication::setApplicationName("T6");
    MainWindow w;
    w.resize(1600, 1000);
    w.show();
    hook(w);
    w.open_project("/tmp/realtest-T6/proj", std::filesystem::path("/tmp/realtest-T6/proj/build"));
    wait_loaded(w);
    std::printf("=== normal mode, title=%s\n", qPrintable(w.windowTitle()));
    scenario(w, "normal_");
    // reopen read-only in the same window
    w.open_read_only("/tmp/realtest-T6/proj/CMakeLists.txt");
    QTest::qWait(2000); wait_loaded(w);
    std::printf("=== read-only mode, title=%s\n", qPrintable(w.windowTitle()));
    scenario(w, "ro_");
    // reopen normal again: does the link still work?
    w.open_project("/tmp/realtest-T6/proj", std::filesystem::path("/tmp/realtest-T6/proj/build"));
    QTest::qWait(3000); wait_loaded(w);
    std::printf("=== normal mode again, title=%s\n", qPrintable(w.windowTitle()));
    report(w, "again_0_loaded");
    click_tree(w, "util"); report(w, "again_1_tree_click_util");
    click_node(w, "core"); report(w, "again_2_graph_click_core");
    // toggle show external (known: clears graph selection)
    w.graph_panel().findChild<QCheckBox*>("show_external")->click(); report(w, "again_3_toggle_external");
    click_node(w, "demo_app"); report(w, "again_4_graph_click_demo_app");
    return 0;
}
