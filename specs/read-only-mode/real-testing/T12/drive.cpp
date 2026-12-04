// Drives the real MainWindow like a user: File > "Open read-only / remote…" and File > "Open…", typing in the
// dialogs, clicking OK, selecting targets; dumps what each panel shows and saves screenshots.
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTableView>
#include <QTest>
#include <QTextBlock>
#include <QTimer>
#include <QTreeView>
#include <cstdio>
#include <functional>

#include "gui/dependency_graph_panel.h"
#include "gui/main_window.h"
#include "gui/project_tree_panel.h"
#include "gui/variables_panel.h"
#include "gui/cmake_file_view.h"

using agentic_cmake::gui::MainWindow;

namespace {

MainWindow* window = nullptr;
QString out_dir;

QAction* action(const char* name) { return window->findChild<QAction*>(name); }

void pump(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QTest::qWait(10);
    }
}

void shot(QWidget* w, const QString& name) {
    w->grab().save(out_dir + "/" + name + ".png");
    std::printf("  screenshot %s.png\n", qPrintable(name));
}

// Answers the modal dialog opened by the action: types `text` in its field `field`, screenshots it, clicks OK.
void answer_dialog(const QString& field, const QString& text, const QString& shot_name,
                   const QString& build_folder = {}) {
    QTimer::singleShot(200, [=] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog == nullptr) {
            std::printf("  !! no modal dialog\n");
            return;
        }
        std::printf("  dialog '%s' opened\n", qPrintable(dialog->windowTitle()));
        auto* edit = dialog->findChild<QLineEdit*>(field);
        QTest::keyClicks(edit, text);
        if (!build_folder.isEmpty()) {
            QTest::keyClicks(dialog->findChild<QLineEdit*>("build_folder"), build_folder);
        }
        pump(50);
        shot(dialog, shot_name);
        auto* ok = dialog->findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
        std::printf("  OK enabled=%d, clicking OK\n", ok->isEnabled());
        QTest::mouseClick(ok, Qt::LeftButton);
    });
}

void wait_loaded() {
    QElapsedTimer t;
    t.start();
    pump(100);
    while ((!action("action_open")->isEnabled() || !window->statusBar()->currentMessage().isEmpty()) &&
           t.elapsed() < 120000) {
        pump(50);
    }
    pump(400);
    std::printf("  loaded after %lld ms\n", static_cast<long long>(t.elapsed()));
}

// Reports and closes every message box that is open.
void message_boxes(const QString& name) {
    for (auto* w : QApplication::topLevelWidgets()) {
        if (auto* box = qobject_cast<QMessageBox*>(w); box != nullptr && box->isVisible()) {
            std::printf("  MESSAGE BOX title='%s' icon=%d text=\n----\n%s\n----\n", qPrintable(box->windowTitle()),
                        static_cast<int>(box->icon()), qPrintable(box->text()));
            shot(box, name);
            QTest::mouseClick(box->button(QMessageBox::Ok), Qt::LeftButton);
            pump(100);
        }
    }
}

void dump_tree_rows(QAbstractItemModel* m, const QModelIndex& parent, int depth) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        const auto idx = m->index(r, 0, parent);
        const auto tip = m->data(idx, Qt::ToolTipRole).toString();
        std::printf("    %s%s%s\n", QString(depth * 2, ' ').toUtf8().constData(),
                    qPrintable(m->data(idx).toString()), tip.isEmpty() ? "" : qPrintable(" [tooltip: " + tip + "]"));
        dump_tree_rows(m, idx, depth + 1);
    }
}

QModelIndex find_row(QAbstractItemModel* m, const QModelIndex& parent, const QString& text) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        const auto idx = m->index(r, 0, parent);
        if (m->data(idx).toString() == text) return idx;
        if (auto f = find_row(m, idx, text); f.isValid()) return f;
    }
    return {};
}

void dump_state(const QString& label) {
    std::printf("== STATE %s\n  title='%s'\n", qPrintable(label), qPrintable(window->windowTitle()));
    auto* tree = window->tree_panel().findChild<QTreeView*>("tree");
    std::printf("  tree:\n");
    dump_tree_rows(tree->model(), {}, 0);
    auto* view = window->graph_panel().findChild<QGraphicsView*>("view");
    std::printf("  graph nodes:\n");
    for (auto* item : view->scene()->items()) {
        if (auto* rect = dynamic_cast<QGraphicsRectItem*>(item)) {
            QString name;
            for (auto* c : rect->childItems())
                if (auto* t = dynamic_cast<QGraphicsSimpleTextItem*>(c)) name = t->text();
            std::printf("    %s pen=%s\n", qPrintable(name),
                        rect->pen().style() == Qt::DashLine ? "dashed" : "solid");
        }
    }
    auto& vars = window->variables_panel();
    auto* table = vars.findChild<QTableView*>("table");
    auto* m = table->model();
    std::printf("  variables (%d rows):\n", m->rowCount());
    for (int r = 0; r < m->rowCount(); ++r) {
        QString line;
        for (int c = 0; c < m->columnCount(); ++c) {
            const auto idx = m->index(r, c);
            const auto f = m->flags(idx);
            line += QString("%1%2%3 | ").arg(m->data(idx).toString(), (f & Qt::ItemIsEditable) ? "{E}" : "",
                                              (f & Qt::ItemIsUserCheckable) ? "{C}" : "");
        }
        std::printf("    %s\n", qPrintable(line));
    }
    std::printf("  Configure visible=%d, Cancel/Discard visible=%d\n",
                vars.findChild<QPushButton*>("configure")->isVisible(),
                vars.findChild<QPushButton*>("cancel")->isVisible());
    auto* text = window->file_view().findChild<QPlainTextEdit*>("text_edit");
    std::printf("  file view: readOnly=%d, %d lines, first line='%s'\n", text->isReadOnly(),
                text->document()->blockCount(), qPrintable(text->document()->firstBlock().text()));
}

void select_target(const QString& label, const QString& name) {
    auto* tree = window->tree_panel().findChild<QTreeView*>("tree");
    const auto idx = find_row(tree->model(), {}, name);
    if (!idx.isValid()) {
        std::printf("  !! row %s not found\n", qPrintable(name));
        return;
    }
    tree->scrollTo(idx);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, {}, tree->visualRect(idx).center());
    pump(300);
    auto* text = window->file_view().findChild<QPlainTextEdit*>("text_edit");
    const auto cursor = text->textCursor();
    std::printf("  selected '%s': view cursor line %d = '%s', highlighted lines=%lld\n", qPrintable(name),
                cursor.blockNumber() + 1, qPrintable(cursor.block().text()),
                static_cast<long long>(text->extraSelections().size()));
    shot(window, label);
}

void open_read_only(const QString& location, const QString& name) {
    std::printf("\n#### File > Open read-only / remote… : %s\n", qPrintable(location));
    answer_dialog("location", location, name + "_dialog");
    action("action_open_read_only")->trigger();
    wait_loaded();
    shot(window, name + "_window");
    message_boxes(name + "_messagebox");
}

void open_normal(const QString& cmake_lists, const QString& name) {
    std::printf("\n#### File > Open… : %s\n", qPrintable(cmake_lists));
    answer_dialog("cmake_lists_path", cmake_lists, name + "_dialog");
    action("action_open")->trigger();
    wait_loaded();
    shot(window, name + "_window");
    message_boxes(name + "_messagebox");
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("AgenticCMakeT12");
    QApplication::setApplicationName("t12");
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const QString scenario = argc > 1 ? argv[1] : "local";
    out_dir = QDir::currentPath() + "/shots";
    QDir().mkpath(out_dir);
    MainWindow w;
    window = &w;
    w.apply_palette(agentic_cmake::gui::startup_palette(QSettings{}));
    w.resize(1400, 900);
    w.show();
    pump(300);
    if (scenario == "menu") {
        auto* menu = w.findChild<QMenu*>("menu_file");
        menu->popup(w.mapToGlobal(QPoint(0, w.menuBar()->height())));
        pump(300);
        shot(menu, "file_menu");
        for (auto* a : menu->actions()) std::printf("  menu entry: '%s'\n", qPrintable(a->text()));
        menu->hide();
        return 0;
    }
    for (int i = 2; i + 1 < argc; i += 2) {
        const QString op = argv[i];
        const QString arg = argv[i + 1];
        const QString name = QString("%1_%2").arg(scenario).arg(i / 2);
        if (op == "ro") {
            open_read_only(arg, name);
            dump_state(name);
        } else if (op == "open") {
            open_normal(arg, name);
            dump_state(name);
        } else if (op == "select") {
            select_target(name + "_select_" + arg.section('/', -1).replace(' ', '_'), arg);
        } else if (op == "graph") {
            auto* view = w.graph_panel().findChild<QGraphicsView*>("view");
            shot(view, name + "_graph");
        }
    }
    return 0;
}
