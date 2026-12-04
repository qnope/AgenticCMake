#include <QApplication>
#include <QCheckBox>
#include <QGraphicsView>
#include <QGraphicsRectItem>
#include <QGraphicsPathItem>
#include <QGraphicsLineItem>
#include <QPixmap>
#include <iostream>
#include "gui/dependency_graph_panel.h"
#include "model/project.h"
using namespace agentic_cmake;
using model::Target; using model::TargetType; using model::Directory;

static model::Project project_a() {
    std::vector<Directory> dirs{Directory{.source_path = ".", .targets = {"app", "core"}}};
    std::vector<Target> t{
        Target{.name = "app", .type = TargetType::Executable, .dependencies = {"core", "Qt6::Widgets"}},
        Target{.name = "core", .type = TargetType::StaticLibrary, .dependencies = {"fmt::fmt", "m"}},
        Target{.name = "Qt6::Widgets", .type = TargetType::SharedLibrary, .external = true},
        Target{.name = "fmt::fmt", .type = TargetType::StaticLibrary, .external = true},
        Target{.name = "m", .type = TargetType::Utility, .external = true},
    };
    return model::Project(dirs, t);
}
static model::Project project_b() {
    std::vector<Directory> dirs{Directory{.source_path = ".", .targets = {"tool", "lib_b", "tests"}}};
    std::vector<Target> t{
        Target{.name = "tool", .type = TargetType::Executable, .dependencies = {"lib_b", "Threads::Threads"}},
        Target{.name = "lib_b", .type = TargetType::SharedLibrary, .dependencies = {"ZLIB::ZLIB"}},
        Target{.name = "tests", .type = TargetType::Executable, .dependencies = {"lib_b", "GTest::gtest"}},
        Target{.name = "Threads::Threads", .type = TargetType::InterfaceLibrary, .external = true},
        Target{.name = "ZLIB::ZLIB", .type = TargetType::SharedLibrary, .external = true},
        Target{.name = "GTest::gtest", .type = TargetType::StaticLibrary, .external = true},
    };
    return model::Project(dirs, t);
}
static void report(const char* step, gui::DependencyGraphPanel& p, QCheckBox* cb) {
    int nodes = 0, other = 0;
    for (auto* it : p.scene().items()) {
        if (!p.scene().name_of(it).empty()) ++nodes; else if (!dynamic_cast<QGraphicsSimpleTextItem*>(it)) ++other;
    }
    std::cout << step << ": checked=" << cb->isChecked() << " nodes=" << nodes << " non-node non-text items=" << other << " total items=" << p.scene().items().size() << " names=";
    for (auto* it : p.scene().items()) if (auto n = p.scene().name_of(it); !n.empty()) std::cout << n << ",";
    std::cout << std::endl;
    QApplication::processEvents();
    p.fit_graph();
    QApplication::processEvents();
    p.grab().save(QString(step) + ".png");
}
int main(int argc, char** argv) {
    QApplication a(argc, argv);
    gui::DependencyGraphPanel panel;
    panel.resize(800, 600);
    panel.show();
    auto* cb = panel.findChild<QCheckBox*>("show_external");
    if (!cb) { std::cout << "no checkbox\n"; return 1; }
    std::cout << "checkbox text: " << cb->text().toStdString() << " checked at start: " << cb->isChecked() << std::endl;
    panel.show_project(project_a());
    report("1_start", panel, cb);
    cb->setChecked(false); report("2_unchecked", panel, cb);
    cb->setChecked(true); report("3_rechecked", panel, cb);
    cb->click(); report("4_clicked_off", panel, cb);
    panel.show_project(project_b()); report("5_project_b_unchecked", panel, cb);
    cb->click(); report("6_project_b_checked", panel, cb);
    std::cout << "all steps done, destroying panel" << std::endl;
    return 0;
}
