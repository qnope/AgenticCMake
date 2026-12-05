#include "gui/dependency_graph_panel.h"

#include <utility>

#include <QCheckBox>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QItemSelectionModel>

#include "gui/graph_view.h"
#include "gui/project_tree_panel.h"
#include "model/external_filter.h"
#include "model/project.h"
#include "model/transitive_reduction.h"

namespace agentic_cmake::gui {

model::Project graph_project(const model::Project& project, bool show_external) {
    return model::without_transitive_dependencies(show_external ? project : model::without_external_targets(project));
}

GraphSelectionLink::GraphSelectionLink(QItemSelectionModel& selection, Selector select_node)
    : selection_(&selection), select_node_(std::move(select_node)) {
    connect(&selection, &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
        if (!clicking_) {
            select_node_(target_name(current));
        }
    });
}

void GraphSelectionLink::node_clicked(const std::string& name) {
    const auto index = selection_ ? target_index(*selection_->model(), name) : QModelIndex{};
    if (clicking_ || !index.isValid()) {
        return;
    }
    clicking_ = true;
    selection_->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    clicking_ = false;
}

void GraphSelectionLink::graph_redrawn() {
    select_node_(selection_ ? target_name(selection_->currentIndex()) : std::string{});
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

void DependencyGraphPanel::show_project(const model::Project& project, const model::ChangedTargets& changed) {
    project_ = project;
    changed_ = changed;
    draw_project();
}

void DependencyGraphPanel::draw_project() {
    silent_ = true;
    scene_.show_project(graph_project(project_, ui_.show_external->isChecked()), changed_);
    silent_ = false;
    if (link_) {
        link_->graph_redrawn();
    }
}

void DependencyGraphPanel::set_palette(const Palette& palette) { scene_.set_palette(palette); }

void DependencyGraphPanel::fit_graph() {
    ui_.view->fitInView(scene_.sceneRect(), Qt::KeepAspectRatio);
    if (ui_.view->transform().m11() > 1) {
        ui_.view->resetTransform();
    }
}

void DependencyGraphPanel::set_selection_model(QItemSelectionModel& selection) {
    link_ = std::make_unique<GraphSelectionLink>(selection, [this](const std::string& name) { select_target(name); });
}

void DependencyGraphPanel::select_target(const std::string& name) {
    auto* node = scene_.node(name);
    silent_ = true;
    scene_.clearSelection();
    if (node) {
        node->setSelected(true);
    }
    silent_ = false;
    if (node) {
        ui_.view->centerOn(node);
    }
}

DependencyGraphScene& DependencyGraphPanel::scene() { return scene_; }

QGraphicsView* DependencyGraphPanel::view() const { return ui_.view; }

void DependencyGraphPanel::notify() const {
    if (silent_ || !link_) {
        return;
    }
    const auto selected = scene_.selectedItems();
    if (selected.size() == 1) {
        if (const auto name = scene_.name_of(selected.front()); !name.empty()) {
            link_->node_clicked(name);
        }
    }
}

}  // namespace agentic_cmake::gui
