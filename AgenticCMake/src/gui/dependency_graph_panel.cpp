#include "gui/dependency_graph_panel.h"

#include <utility>

#include <QCheckBox>
#include <QGraphicsRectItem>
#include <QGraphicsView>

#include "gui/graph_view.h"
#include "model/external_filter.h"
#include "model/project.h"

namespace agentic_cmake::gui {

model::Project graph_project(const model::Project& project, bool show_external) {
    return show_external ? project : model::without_external_targets(project);
}

DependencyGraphPanel::DependencyGraphPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.view->setScene(&scene_);
    new GraphViewNavigation(*ui_.view);
    connect(&scene_, &QGraphicsScene::selectionChanged, this, [this] {
        scene_.mark_selection();
        notify();
    });
    connect(ui_.show_external, &QCheckBox::toggled, this, [this] { draw_project(); });
}

DependencyGraphPanel::~DependencyGraphPanel() { disconnect(&scene_, nullptr, this, nullptr); }

void DependencyGraphPanel::show_project(const model::Project& project) {
    project_ = project;
    draw_project();
}

void DependencyGraphPanel::draw_project() {
    silent_ = true;
    scene_.show_project(graph_project(project_, ui_.show_external->isChecked()));
    silent_ = false;
}

void DependencyGraphPanel::set_palette(const Palette& palette) { scene_.set_palette(palette); }

void DependencyGraphPanel::fit_graph() {
    ui_.view->fitInView(scene_.sceneRect(), Qt::KeepAspectRatio);
    if (ui_.view->transform().m11() > 1) {
        ui_.view->resetTransform();
    }
}

void DependencyGraphPanel::on_target_clicked(Listener listener) { listener_ = std::move(listener); }

void DependencyGraphPanel::select_target(const std::string& name) {
    auto* node = scene_.node(name);
    if (!node) {
        return;
    }
    silent_ = true;
    scene_.clearSelection();
    node->setSelected(true);
    silent_ = false;
    ui_.view->centerOn(node);
}

DependencyGraphScene& DependencyGraphPanel::scene() { return scene_; }

QGraphicsView* DependencyGraphPanel::view() const { return ui_.view; }

void DependencyGraphPanel::notify() const {
    if (silent_ || !listener_) {
        return;
    }
    const auto selected = scene_.selectedItems();
    if (selected.size() == 1) {
        if (const auto name = scene_.name_of(selected.front()); !name.empty()) {
            listener_(name);
        }
    }
}

}  // namespace agentic_cmake::gui
