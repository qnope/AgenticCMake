#pragma once

#include <concepts>
#include <functional>
#include <map>
#include <memory>

#include <QAbstractItemModel>
#include <QVariant>

#include "model/tree_node.h"

namespace agentic_cmake::model {

// A read-only tree that owns one invisible root node: its children are the top-level rows.
// The nodes are moved in, never copied; each change made through their NodeBase
// functions notifies the views. Each role has one accessor for the node.
template <class Node>
class TreeModel : public QAbstractItemModel {
    static_assert(NodeConcept<Node> && std::derived_from<Node, NodeBase<Node>>,
                  "a tree node owns its children, points to its parent and derives from NodeBase");

public:
    using Accessor = std::function<QVariant(const Node&)>;
    using Predicate = std::function<bool(const Node&)>;
    using Roles = std::map<int, Accessor>;

    explicit TreeModel(std::unique_ptr<Node> root, Roles roles = {}, QObject* parent = nullptr)
        : QAbstractItemModel(parent), root_(std::move(root)), roles_(std::move(roles)) {
        NodeBase<Node>::attach(*root_, this);
    }

    Node& root() { return *root_; }
    const Node& root() const { return *root_; }

    const Node& node(const QModelIndex& index) const { return *node_at(index); }

    // The index of the first node, depth first, that matches; invalid when none does.
    QModelIndex find(const Predicate& matches) const { return find_under(*root_, matches); }

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override {
        const auto& siblings = node_or_root(parent).children();
        if (row < 0 || column != 0 || row >= static_cast<int>(siblings.size())) {
            return {};
        }
        return createIndex(row, column, siblings[static_cast<std::size_t>(row)].get());
    }

    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid()) {
            return {};
        }
        return node_at(child)->parent()->model_index();
    }

    int rowCount(const QModelIndex& parent = {}) const override {
        if (parent.column() > 0) {
            return 0;
        }
        return static_cast<int>(node_or_root(parent).children().size());
    }

    int columnCount(const QModelIndex& = {}) const override { return 1; }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid()) {
            return {};
        }
        const auto accessor = roles_.find(role);
        return accessor == roles_.end() ? QVariant{} : accessor->second(node(index));
    }

private:
    friend class NodeBase<Node>;

    static Node* node_at(const QModelIndex& index) { return static_cast<Node*>(index.internalPointer()); }

    const Node& node_or_root(const QModelIndex& index) const { return index.isValid() ? *node_at(index) : *root_; }

    static QModelIndex find_under(const Node& parent, const Predicate& matches) {
        for (const auto& child : parent.children()) {
            if (matches(*child)) {
                return child->model_index();
            }
            if (const auto found = find_under(*child, matches); found.isValid()) {
                return found;
            }
        }
        return {};
    }

    std::unique_ptr<Node> root_;
    Roles roles_;
};

}  // namespace agentic_cmake::model
