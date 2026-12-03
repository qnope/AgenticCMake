// Real-use driver: opens a project in the real MainWindow, clicks tree nodes with real mouse events, grabs the window.
#include <QApplication>
#include <QElapsedTimer>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QtTest/QtTest>
#include <QTreeView>
#include <iostream>
#include "gui/main_window.h"
#include "gui/cmake_file_view.h"
#include "gui/project_tree_panel.h"
#include "model/project_tree_model.h"

using namespace agentic_cmake;

static void wait_ms(int ms) { QElapsedTimer t; t.start(); while (t.elapsed() < ms) { QApplication::processEvents(); QTest::qWait(10); } }

static QModelIndex find(QAbstractItemModel* m, const QModelIndex& parent, const QString& label, bool want_target, gui::ProjectTreePanel& panel) {
    for (int r = 0; r < m->rowCount(parent); ++r) {
        auto i = m->index(r, 0, parent);
        // targets are leaves whose label equals the name; directories usually have children
        if (i.data().toString() == label && (m->rowCount(i) == 0) == want_target) return i;
        auto f = find(m, i, label, want_target, panel);
        if (f.isValid()) return f;
    }
    return {};
}

static void report(gui::MainWindow& w, const char* name, const QString& out) {
    auto* edit = w.file_view().findChild<QPlainTextEdit*>("text_edit");
    std::cout << "== " << name << "\n  first line of file: " << edit->document()->firstBlock().text().toStdString()
              << "\n  first visible line: " << edit->cursorForPosition(QPoint(2, 2)).blockNumber() + 1
              << "\n  highlighted lines:";
    for (const auto& s : edit->extraSelections()) std::cout << ' ' << s.cursor.blockNumber() + 1;
    std::cout << "\n  cursor line: " << edit->textCursor().blockNumber() + 1 << "\n";
    w.grab().save(out + "/" + name + ".png");
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    std::filesystem::path source = argv[1];
    QString out = argv[2];
    std::string zero_target = argc > 3 ? argv[3] : "";
    gui::MainWindow w([zero_target](const auto& s, const auto& b, const auto& c) {
        auto r = loader::load_project(s, b, c);
        if (r) {
            std::vector<model::Target> ts = r->project.targets();
            for (auto& t : ts) {
                if (t.name == zero_target) t.definition_line = 0;
                std::cout << "target " << t.name << " " << t.definition_file << ":" << t.definition_line << "\n";
            }
            r->project = model::Project(r->project.directories(), ts);
        }
        return r;
    });
    w.resize(1400, 900);
    w.show();
    w.open_project(source, std::nullopt);
    auto* tree = w.tree_panel().findChild<QTreeView*>("tree");
    for (int i = 0; i < 300 && (!tree->model() || tree->model()->rowCount() == 0); ++i) wait_ms(100);
    wait_ms(300);
    for (int k = 4; k + 1 < argc + 1 && k < argc; k += 2) {
        QString kind = argv[k], label = argv[k + 1];
        auto idx = find(tree->model(), {}, label, kind == "target", w.tree_panel());
        if (!idx.isValid()) { std::cout << "NOT FOUND " << label.toStdString() << "\n"; continue; }
        tree->scrollTo(idx);
        QTest::mouseClick(tree->viewport(), Qt::LeftButton, {}, tree->visualRect(idx).center());
        wait_ms(300);
        report(w, (kind + "_" + label).toStdString().c_str(), out);
    }
    return 0;
}
