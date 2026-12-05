#include "gui/dependency_graph_scene.h"

#include <algorithm>
#include <optional>

#include <QBrush>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>
#include <QPolygonF>

#include "model/graph_layout.h"
#include "model/project.h"

namespace agentic_cmake::gui {

namespace {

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

}  // namespace

std::vector<NodeBox> node_boxes(const Palette& palette, const model::Project& project,
                                const model::ChangedTargets& changed) {
    const auto layout = model::layout_graph(project);
    int top_row = 0;
    for (const auto& placement : layout) {
        top_row = std::max(top_row, placement.row);
    }
    std::vector<NodeBox> boxes;
    for (const auto& placement : layout) {
        const auto target = project.find_target(placement.name);
        const auto fill = node_color(palette, *target);
        boxes.push_back({.name = placement.name,
                         .rect = QRectF(position_of(placement, top_row), QSizeF(NodeWidth, NodeHeight)),
                         .color = to_qcolor(fill),
                         .text_color = to_qcolor(label_color(palette, fill)),
                         .conditional = target->conditional,
                         .changed = changed.contains(placement.name)});
    }
    return boxes;
}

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

QPen node_pen(const Palette& palette, bool selected, bool conditional) {
    auto pen = selected ? QPen(SelectionColor, 4) : QPen(to_qcolor(palette.text));
    pen.setStyle(conditional ? Qt::DashLine : Qt::SolidLine);
    return pen;
}

void DependencyGraphScene::show_project(const model::Project& project, const model::ChangedTargets& changed) {
    nodes_.clear();
    conditional_nodes_.clear();
    clear();
    const auto boxes = node_boxes(palette_, project, changed);
    for (const auto& box : boxes) {
        add_node(box);
    }
    for (const auto& line : dependency_lines(project, boxes)) {
        add_arrow(line);
    }
    setSceneRect(itemsBoundingRect().adjusted(-40, -40, 40, 40));
}

QGraphicsRectItem* DependencyGraphScene::node(const std::string& name) const {
    const auto found = nodes_.find(name);
    return found == nodes_.end() ? nullptr : found->second;
}

void DependencyGraphScene::mark_selection() {
    for (const auto& [name, node] : nodes_) {
        node->setPen(node_pen(palette_, node->isSelected(), conditional_nodes_.contains(name)));
    }
}

std::string DependencyGraphScene::name_of(const QGraphicsItem* item) const {
    for (const auto& [name, node] : nodes_) {
        if (node == item) {
            return name;
        }
    }
    return {};
}

void DependencyGraphScene::set_palette(const Palette& palette) { palette_ = palette; }

void DependencyGraphScene::add_node(const NodeBox& box) {
    auto* node = addRect(0, 0, NodeWidth, NodeHeight, node_pen(palette_, false, box.conditional), QBrush(box.color));
    node->setPos(box.rect.topLeft());
    node->setFlag(QGraphicsItem::ItemIsSelectable);
    node->setZValue(1);
    auto* label = new QGraphicsSimpleTextItem(QString::fromStdString(box.name), node);
    label->setBrush(box.text_color);
    auto font = label->font();
    font.setBold(box.changed);
    label->setFont(font);
    label->setPos((NodeWidth - label->boundingRect().width()) / 2,
                  (NodeHeight - label->boundingRect().height()) / 2);
    nodes_[box.name] = node;
    if (box.conditional) {
        conditional_nodes_.insert(box.name);
    }
}

void DependencyGraphScene::add_arrow(const QLineF& line) {
    const QPen pen(QColor(0x80, 0x80, 0x80), 2);
    auto* arrow = addLine(line, pen);
    auto* head = new QGraphicsPolygonItem(arrow_head(line), arrow);
    head->setPen(pen);
    head->setBrush(pen.color());
}

}  // namespace agentic_cmake::gui
