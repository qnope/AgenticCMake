module;

#include <QAbstractItemModel>
#include <QVariant>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

export module agentic_cmake.model.tree_model;

export namespace agentic_cmake::model {

// A read-only tree that owns its nodes: they are moved in, never copied.
// Each node names its parent (by position in the vector) through an accessor;
// nodes without a parent are the top-level rows, in vector order.
// Each role has one accessor for the node.
template <class Node>
class TreeModel : public QAbstractItemModel {
public:
    using ParentOf = std::function<std::optional<std::size_t>(const Node&)>;
    using Accessor = std::function<QVariant(const Node&)>;
    using Predicate = std::function<bool(const Node&)>;
    using Roles = std::map<int, Accessor>;

    TreeModel(std::vector<Node> nodes, ParentOf parent_of, Roles roles = {}, QObject* parent = nullptr)
        : QAbstractItemModel(parent), nodes_(std::move(nodes)), parent_of_(std::move(parent_of)),
          roles_(std::move(roles)), children_(nodes_.size()) {
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            const auto node_parent = parent_of_(nodes_[i]);
            (node_parent ? children_[*node_parent] : top_level_).push_back(i);
        }
    }

    const Node& node(const QModelIndex& index) const { return nodes_[position(index)]; }

    QModelIndex find(const Predicate& matches) const {
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            if (matches(nodes_[i])) {
                return index_of(i);
            }
        }
        return {};
    }

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override {
        const auto& siblings = children_of(parent);
        if (row < 0 || column != 0 || row >= static_cast<int>(siblings.size())) {
            return {};
        }
        return createIndex(row, column, static_cast<quintptr>(siblings[static_cast<std::size_t>(row)]));
    }

    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid()) {
            return {};
        }
        const auto node_parent = parent_of_(nodes_[position(child)]);
        return node_parent ? index_of(*node_parent) : QModelIndex{};
    }

    int rowCount(const QModelIndex& parent = {}) const override {
        return static_cast<int>(children_of(parent).size());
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
    static std::size_t position(const QModelIndex& index) { return static_cast<std::size_t>(index.internalId()); }

    const std::vector<std::size_t>& children_of(const QModelIndex& parent) const {
        return parent.isValid() ? children_[position(parent)] : top_level_;
    }

    QModelIndex index_of(std::size_t node_position) const {
        const auto node_parent = parent_of_(nodes_[node_position]);
        const auto& siblings = node_parent ? children_[*node_parent] : top_level_;
        for (std::size_t row = 0; row < siblings.size(); ++row) {
            if (siblings[row] == node_position) {
                return createIndex(static_cast<int>(row), 0, static_cast<quintptr>(node_position));
            }
        }
        return {};
    }

    std::vector<Node> nodes_;
    ParentOf parent_of_;
    Roles roles_;
    std::vector<std::vector<std::size_t>> children_;
    std::vector<std::size_t> top_level_;
};

}  // namespace agentic_cmake::model
