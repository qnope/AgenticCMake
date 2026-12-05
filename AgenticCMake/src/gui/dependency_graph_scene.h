#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <QColor>
#include <QGraphicsScene>
#include <QLineF>
#include <QPen>
#include <QRectF>

#include "gui/fwd_decls.h"
#include "gui/palette.h"
#include "model/fwd_decls.h"
#include "model/project_tree_model.h"

namespace agentic_cmake::gui {

// The place and color of a target's node in the scene.
struct NodeBox {
    std::string name;
    QRectF rect;
    QColor color;
    QColor text_color;
    bool conditional = false;
    // A target that the pending edits changed: its name is bold.
    bool changed = false;
};

// One box per target, the targets of higher layout rows above the lower ones.
std::vector<NodeBox> node_boxes(const Palette& palette, const model::Project& project,
                                const model::ChangedTargets& changed = {});

// One line per dependency, from the target's box to its dependency's box.
std::vector<QLineF> dependency_lines(const model::Project& project, const std::vector<NodeBox>& boxes);

// A thick highlight outline for a selected node, a thin one in the palette's
// text color for the others, so that it stands out on the background;
// dashed for a conditional target, solid for the others.
QPen node_pen(const Palette& palette, bool selected, bool conditional);

// The scene of the dependency graph: one node per target, one arrow per dependency.
class DependencyGraphScene : public QGraphicsScene {
public:
    using QGraphicsScene::QGraphicsScene;

    // Draws the project, the names of the changed targets in bold.
    void show_project(const model::Project& project, const model::ChangedTargets& changed = {});

    [[nodiscard]] QGraphicsRectItem* node(const std::string& name) const;

    void mark_selection();

    // The target name of a node, or an empty string for another item.
    [[nodiscard]] std::string name_of(const QGraphicsItem* item) const;

    // The palette of the next show_project().
    void set_palette(const Palette& palette);

private:
    void add_node(const NodeBox& box);
    void add_arrow(const QLineF& line);

    std::map<std::string, QGraphicsRectItem*> nodes_;
    std::set<std::string> conditional_nodes_;
    Palette palette_ = palette_by_id("dark");
};

}  // namespace agentic_cmake::gui
