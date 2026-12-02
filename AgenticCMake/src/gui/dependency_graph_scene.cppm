module;

#include <QBrush>
#include <QColor>
#include <QGraphicsLineItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QLineF>
#include <QPen>
#include <QPolygonF>
#include <QRectF>
#include <QSizeF>

export module agentic_cmake.gui.dependency_graph_scene;

import std;

import agentic_cmake.model.project;
import agentic_cmake.model.graph_layout;
import agentic_cmake.gui.palette;

namespace agentic_cmake::gui {

constexpr qreal NodeWidth = 140;
constexpr qreal NodeHeight = 40;
constexpr qreal ColumnSpacing = 180;
constexpr qreal RowSpacing = 100;
constexpr qreal ArrowHeadSize = 8;
const QColor SelectionColor(0xff, 0x6a, 0x00);

QColor to_qcolor(Color color) { return QColor(color.red, color.green, color.blue); }

constexpr double ReadableContrast = 4.5;

// Of the two colors, the one that stands out more on the fill.
Color more_contrasted(Color first, Color second, Color fill) {
    return contrast_ratio(first, fill) >= contrast_ratio(second, fill) ? first : second;
}

// The palette's text or window color, whichever stands out more on the fill,
// or black or white when neither is readable on it.
Color label_color(const Palette& palette, Color fill) {
    const auto best = more_contrasted(palette.text, palette.window, fill);
    return contrast_ratio(best, fill) >= ReadableContrast ? best : more_contrasted(hex(0x000000), hex(0xffffff), fill);
}

QPointF position_of(const model::NodePlacement& placement, int top_row) {
    return {placement.column * ColumnSpacing, (top_row - placement.row) * RowSpacing};
}

QPolygonF arrow_head(const QLineF& line) {
    const QLineF back(line.p2(), line.p1());
    QLineF left = back;
    left.setLength(ArrowHeadSize);
    left.setAngle(back.angle() + 25);
    QLineF right = back;
    right.setLength(ArrowHeadSize);
    right.setAngle(back.angle() - 25);
    return QPolygonF({line.p2(), left.p2(), right.p2()});
}

}  // namespace agentic_cmake::gui

export namespace agentic_cmake::gui {

// The place and color of a target's node in the scene.
struct NodeBox {
    std::string name;
    QRectF rect;
    QColor color;
    QColor text_color;
};

// One box per target, the targets of higher layout rows above the lower ones.
std::vector<NodeBox> node_boxes(const Palette& palette, const model::Project& project) {
    const auto layout = model::layout_graph(project);
    int top_row = 0;
    for (const auto& placement : layout) {
        top_row = std::max(top_row, placement.row);
    }
    std::vector<NodeBox> boxes;
    for (const auto& placement : layout) {
        const auto fill = type_color(palette, project.find_target(placement.name)->type);
        boxes.push_back({.name = placement.name,
                         .rect = QRectF(position_of(placement, top_row), QSizeF(NodeWidth, NodeHeight)),
                         .color = to_qcolor(fill),
                         .text_color = to_qcolor(label_color(palette, fill))});
    }
    return boxes;
}

// One line per dependency, from the target's box to its dependency's box.
std::vector<QLineF> dependency_lines(const model::Project& project, const std::vector<NodeBox>& boxes) {
    const auto rect_of = [&](const std::string& name) -> std::optional<QRectF> {
        const auto found = std::ranges::find(boxes, name, &NodeBox::name);
        return found == boxes.end() ? std::nullopt : std::optional{found->rect};
    };
    std::vector<QLineF> lines;
    for (const auto& target : project.targets()) {
        for (const auto& dependency : target.dependencies) {
            const auto from = rect_of(target.name);
            const auto to = rect_of(dependency);
            if (!from || !to) {
                continue;
            }
            const bool down = from->center().y() < to->center().y();
            lines.emplace_back(QPointF(from->center().x(), down ? from->bottom() : from->top()),
                               QPointF(to->center().x(), down ? to->top() : to->bottom()));
        }
    }
    return lines;
}

// A thick highlight outline for a selected node, a thin black one for the others.
QPen node_pen(bool selected) { return selected ? QPen(SelectionColor, 4) : QPen(Qt::black); }

// The scene of the dependency graph: one node per target, one arrow per dependency.
class DependencyGraphScene : public QGraphicsScene {
public:
    using QGraphicsScene::QGraphicsScene;

    void show_project(const model::Project& project) {
        nodes_.clear();
        clear();
        const auto boxes = node_boxes(palette_, project);
        for (const auto& box : boxes) {
            add_node(box);
        }
        for (const auto& line : dependency_lines(project, boxes)) {
            add_arrow(line);
        }
        setSceneRect(itemsBoundingRect().adjusted(-40, -40, 40, 40));
    }

    [[nodiscard]] QGraphicsRectItem* node(const std::string& name) const {
        const auto found = nodes_.find(name);
        return found == nodes_.end() ? nullptr : found->second;
    }

    void mark_selection() {
        for (const auto& [name, node] : nodes_) {
            node->setPen(node_pen(node->isSelected()));
        }
    }

    // The target name of a node, or an empty string for another item.
    [[nodiscard]] std::string name_of(const QGraphicsItem* item) const {
        for (const auto& [name, node] : nodes_) {
            if (node == item) {
                return name;
            }
        }
        return {};
    }

    // The palette of the next show_project().
    void set_palette(const Palette& palette) { palette_ = palette; }

private:
    void add_node(const NodeBox& box) {
        auto* node = addRect(0, 0, NodeWidth, NodeHeight, node_pen(false), QBrush(box.color));
        node->setPos(box.rect.topLeft());
        node->setFlag(QGraphicsItem::ItemIsSelectable);
        node->setZValue(1);
        auto* label = new QGraphicsSimpleTextItem(QString::fromStdString(box.name), node);
        label->setBrush(box.text_color);
        label->setPos((NodeWidth - label->boundingRect().width()) / 2,
                      (NodeHeight - label->boundingRect().height()) / 2);
        nodes_[box.name] = node;
    }

    void add_arrow(const QLineF& line) {
        const QPen pen(QColor(0x80, 0x80, 0x80), 2);
        auto* arrow = addLine(line, pen);
        auto* head = new QGraphicsPolygonItem(arrow_head(line), arrow);
        head->setPen(pen);
        head->setBrush(pen.color());
    }

    std::map<std::string, QGraphicsRectItem*> nodes_;
    Palette palette_ = palette_by_id("dark");
};

}  // namespace agentic_cmake::gui
