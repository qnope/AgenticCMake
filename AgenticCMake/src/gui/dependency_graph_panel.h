#pragma once

#include <functional>
#include <string>

#include <QWidget>

#include "gui/dependency_graph_scene.h"
#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "ui_dependency_graph_panel.h"

namespace agentic_cmake::gui {

// The panel of the dependency graph; it reports the target the user clicks.
class DependencyGraphPanel : public QWidget {
public:
    using Listener = std::function<void(const std::string&)>;

    explicit DependencyGraphPanel(QWidget* parent = nullptr);
    ~DependencyGraphPanel() override;

    void show_project(const model::Project& project);

    // The colors of the nodes, used from the next show_project().
    void set_palette(const Palette& palette);

    // Shows the whole graph in the view, keeping its aspect ratio and never enlarging it.
    void fit_graph();

    void on_target_clicked(Listener listener);

    // Selects and centers the target's node without notifying the listener.
    void select_target(const std::string& name);

    [[nodiscard]] DependencyGraphScene& scene();
    [[nodiscard]] QGraphicsView* view() const;

private:
    void notify() const;

    Ui::DependencyGraphPanel ui_;
    DependencyGraphScene scene_;
    Listener listener_;
    bool silent_ = false;
};

}  // namespace agentic_cmake::gui
