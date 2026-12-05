#pragma once

#include <functional>
#include <memory>
#include <string>

#include <QObject>
#include <QPointer>
#include <QWidget>

#include "gui/dependency_graph_scene.h"
#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "ui_dependency_graph_panel.h"

namespace agentic_cmake::gui {

// The project the graph draws: the project itself, or without its external targets when they are hidden,
// in both cases without its transitive dependencies.
model::Project graph_project(const model::Project& project, bool show_external);

// Keeps the graph and the shared selection model of the project tree on the same target: the current target
// node is selected in the graph, no node is selected when the current index is no target, and a node the user clicks in the graph becomes the current index.
class GraphSelectionLink : public QObject {
public:
    // Selects and centers the node of a target in the graph; an empty name selects no node.
    using Selector = std::function<void(const std::string&)>;

    GraphSelectionLink(QItemSelectionModel& selection, Selector select_node);

    // The user selected the node of this target in the graph.
    void node_clicked(const std::string& name);

    // The graph was drawn again and lost its selection: selects the node of the current target again,
    // without changing the current index.
    void graph_redrawn();

private:
    QPointer<QItemSelectionModel> selection_;
    Selector select_node_;
    bool clicking_ = false;
};

// The panel of the dependency graph; it follows and sets the current index of the shared selection model.
class DependencyGraphPanel : public QWidget {
public:
    explicit DependencyGraphPanel(QWidget* parent = nullptr);
    ~DependencyGraphPanel() override;

    // Draws the project, without its external targets while "Show external dependencies" is unchecked, the
    // changed targets in bold.
    void show_project(const model::Project& project, const model::ChangedTargets& changed = {});

    // The colors of the nodes, used from the next show_project().
    void set_palette(const Palette& palette);

    // Shows the whole graph in the view, keeping its aspect ratio and never enlarging it.
    void fit_graph();

    // Links the graph to the shared selection model of the project tree, which outlives the panel.
    void set_selection_model(QItemSelectionModel& selection);

    [[nodiscard]] DependencyGraphScene& scene();
    [[nodiscard]] QGraphicsView* view() const;

private:
    void draw_project();
    // Selects and centers the target's node, or no node when it has none, without reporting it as a click.
    void select_target(const std::string& name);
    void notify() const;

    Ui::DependencyGraphPanel ui_;
    DependencyGraphScene scene_;
    model::Project project_;
    model::ChangedTargets changed_;
    std::unique_ptr<GraphSelectionLink> link_;
    bool silent_ = false;
};

}  // namespace agentic_cmake::gui
