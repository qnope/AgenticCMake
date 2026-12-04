// Real test of T9: a project where app is conditional and core is not.
#include <cstdio>
#include <QApplication>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QPixmap>
#include <QToolTip>
#include <QTreeView>
#include "gui/dependency_graph_panel.h"
#include "gui/dependency_graph_scene.h"
#include "gui/main_window.h"
#include "gui/palette.h"
#include "model/project.h"
#include "model/project_tree_model.h"

using namespace agentic_cmake;

static const char* style_name(Qt::PenStyle s) {
    return s == Qt::DashLine ? "DashLine" : s == Qt::SolidLine ? "SolidLine" : "other";
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const QString out = argv[1];
    model::Project project({model::Directory{.source_path = ".", .targets = {"app", "core"}}},
                           {model::Target{.name = "app", .type = model::TargetType::Executable,
                                          .dependencies = {"core"}, .conditional = true},
                            model::Target{.name = "core", .type = model::TargetType::StaticLibrary}});
    for (const auto& palette : gui::built_in_palettes()) {
        gui::apply_to_application(palette);
        QWidget window;
        auto* layout = new QHBoxLayout(&window);
        auto* tree = new QTreeView;
        model::ProjectTreeModel model(project, "/tmp/proj");
        tree->setModel(&model);
        tree->expandAll();
        auto* graph = new gui::DependencyGraphPanel;
        graph->set_palette(palette);
        graph->show_project(project);
        layout->addWidget(tree);
        layout->addWidget(graph, 2);
        window.resize(900, 450);
        window.show();
        graph->view()->scale(2, 2);
        QApplication::processEvents();
        const auto id = QString::fromUtf8(palette.id.data(), palette.id.size());
        window.grab().save(out + "/window_" + id + ".png");
        graph->view()->grab().save(out + "/graph_" + id + ".png");
        for (const char* name : {"app", "core"}) {
            auto pen = graph->scene().node(name)->pen();
            std::printf("[%s] graph node %s pen=%s color=%s width=%g fill=%s background=%s\n", palette.id.data(), name,
                        style_name(pen.style()), qPrintable(pen.color().name()), pen.widthF(),
                        qPrintable(graph->scene().node(name)->brush().color().name()),
                        qPrintable(graph->view()->backgroundBrush().style() == Qt::NoBrush
                                       ? graph->view()->palette().color(QPalette::Base).name()
                                       : graph->view()->backgroundBrush().color().name()));
            auto index = model.find_target(name);
            auto tip = model.data(index, Qt::ToolTipRole);
            std::printf("[%s] tree row %s tooltip valid=%d text=\"%s\"\n", palette.id.data(), name, tip.isValid(),
                        qPrintable(tip.toString()));
        }
        // Select app, then unselect: the outline must stay dashed.
        graph->select_target("app");
        QApplication::processEvents();
        std::printf("[%s] app selected pen=%s; core pen=%s\n", palette.id.data(),
                    style_name(graph->scene().node("app")->pen().style()),
                    style_name(graph->scene().node("core")->pen().style()));
        graph->view()->grab().save(out + "/graph_selected_app_" + id + ".png");
        graph->select_target("core");
        QApplication::processEvents();
        std::printf("[%s] core selected: app pen=%s core pen=%s\n", palette.id.data(),
                    style_name(graph->scene().node("app")->pen().style()),
                    style_name(graph->scene().node("core")->pen().style()));
        // Tooltip as the user sees it when hovering the app row.
        auto rect = tree->visualRect(model.find_target("app"));
        QToolTip::showText(tree->viewport()->mapToGlobal(rect.center()), model.data(model.find_target("app"), Qt::ToolTipRole).toString(), tree);
        QApplication::processEvents();
        for (auto* w : QApplication::topLevelWidgets()) {
            if (w->inherits("QTipLabel") && w->isVisible()) {
                w->grab().save(out + "/tooltip_" + id + ".png");
            }
        }
        QToolTip::hideText();
    }
    return 0;
}
