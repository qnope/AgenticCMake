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

#include <map>
#include <numbers>
#include <string>
#include <vector>

export module agentic_cmake.gui.dependency_graph_scene;

import agentic_cmake.model.project;
import agentic_cmake.model.graph_layout;

namespace agentic_cmake::gui {

constexpr qreal NodeWidth = 140;
constexpr qreal NodeHeight = 40;
constexpr qreal ColumnSpacing = 180;
constexpr qreal RowSpacing = 100;
constexpr qreal ArrowHeadSize = 8;
const QColor SelectionColor(0xff, 0x6a, 0x00);

// Saturated mid-tone colors, readable with dark text in light and dark palettes.
QColor color_of(model::TargetType type) {
    switch (type) {
        case model::TargetType::Executable: return QColor(0x6f, 0xb7, 0xff);
        case model::TargetType::StaticLibrary: return QColor(0x7d, 0xd8, 0x8a);
        case model::TargetType::SharedLibrary: return QColor(0xff, 0xc1, 0x5e);
        case model::TargetType::ModuleLibrary: return QColor(0xd9, 0x9c, 0xff);
        case model::TargetType::ObjectLibrary: return QColor(0x5e, 0xd6, 0xcf);
        case model::TargetType::InterfaceLibrary: return QColor(0xff, 0x8f, 0x8f);
        case model::TargetType::Utility: return QColor(0xc8, 0xc8, 0xc8);
    }
    return Qt::gray;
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

// The scene of the dependency graph: one node per target, one arrow per dependency.
class DependencyGraphScene : public QGraphicsScene {
public:
    using QGraphicsScene::QGraphicsScene;

    void show_project(const model::Project& project) {
        nodes_.clear();
        clear();
        arrows_.clear();
        add_nodes(project);
        for (const auto& target : project.targets()) {
            for (const auto& dependency : target.dependencies) {
                add_arrow(target.name, dependency);
            }
        }
        setSceneRect(itemsBoundingRect().adjusted(-40, -40, 40, 40));
    }

    [[nodiscard]] std::vector<QGraphicsRectItem*> nodes() const {
        std::vector<QGraphicsRectItem*> result;
        for (const auto& [name, node] : nodes_) {
            result.push_back(node);
        }
        return result;
    }

    [[nodiscard]] QGraphicsRectItem* node(const std::string& name) const {
        const auto found = nodes_.find(name);
        return found == nodes_.end() ? nullptr : found->second;
    }

    [[nodiscard]] const std::vector<QGraphicsLineItem*>& arrows() const { return arrows_; }

    // Gives the selected nodes a thick highlight outline and the others a thin black one.
    void mark_selection() {
        for (const auto& [name, node] : nodes_) {
            node->setPen(node->isSelected() ? QPen(SelectionColor, 4) : QPen(Qt::black));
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

private:
    void add_nodes(const model::Project& project) {
        const auto layout = model::layout_graph(project);
        int top_row = 0;
        for (const auto& placement : layout) {
            top_row = std::max(top_row, placement.row);
        }
        for (const auto& placement : layout) {
            add_node(placement.name, project.find_target(placement.name)->type, position_of(placement, top_row));
        }
    }

    void add_node(const std::string& name, model::TargetType type, QPointF position) {
        auto* node = addRect(0, 0, NodeWidth, NodeHeight, QPen(Qt::black), QBrush(color_of(type)));
        node->setPos(position);
        node->setFlag(QGraphicsItem::ItemIsSelectable);
        node->setZValue(1);
        auto* label = new QGraphicsSimpleTextItem(QString::fromStdString(name), node);
        label->setBrush(Qt::black);
        label->setPos((NodeWidth - label->boundingRect().width()) / 2,
                      (NodeHeight - label->boundingRect().height()) / 2);
        nodes_[name] = node;
    }

    void add_arrow(const std::string& from, const std::string& to) {
        const auto* source = node(from);
        const auto* destination = node(to);
        if (!source || !destination) {
            return;
        }
        const auto from_rect = source->sceneBoundingRect();
        const auto to_rect = destination->sceneBoundingRect();
        const bool down = from_rect.center().y() < to_rect.center().y();
        const QLineF line(QPointF(from_rect.center().x(), down ? from_rect.bottom() : from_rect.top()),
                          QPointF(to_rect.center().x(), down ? to_rect.top() : to_rect.bottom()));
        const QPen pen(QColor(0x80, 0x80, 0x80), 2);
        auto* arrow = addLine(line, pen);
        auto* head = new QGraphicsPolygonItem(arrow_head(line), arrow);
        head->setPen(pen);
        head->setBrush(pen.color());
        arrows_.push_back(arrow);
    }

    std::map<std::string, QGraphicsRectItem*> nodes_;
    std::vector<QGraphicsLineItem*> arrows_;
};

}  // namespace agentic_cmake::gui
