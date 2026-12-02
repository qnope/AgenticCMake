#pragma once

#include <algorithm>
#include <concepts>
#include <memory>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// A node of a tree: it owns its children and points to its parent (null for the root).
template <class Node>
concept NodeConcept = requires(Node& node, const Node& const_node) {
    { node.children() } -> std::same_as<std::vector<std::unique_ptr<Node>>&>;
    { const_node.children() } -> std::same_as<const std::vector<std::unique_ptr<Node>>&>;
    { const_node.parent() } -> std::convertible_to<const Node*>;
};

// The base of every node of a TreeModel (CRTP): it knows the model the node is in,
// and notifies it of the changes made on the node. Outside a model, it does nothing.
template <class Derived>
class NodeBase {
public:
    // The index of this node, invalid for the root or outside a model.
    QModelIndex model_index() const {
        const auto& self = derived();
        const auto* parent = self.parent();
        if (model_ == nullptr || parent == nullptr) {
            return {};
        }
        const auto& siblings = parent->children();
        const auto found = std::ranges::find(siblings, &self, &std::unique_ptr<Derived>::get);
        return model_->createIndex(static_cast<int>(found - siblings.begin()), 0, const_cast<Derived*>(&self));
    }

    void begin_insert(int first, int last) {
        if (model_ != nullptr) {
            model_->beginInsertRows(model_index(), first, last);
        }
    }

    // Links the new children to the model, then notifies it.
    void end_insert() {
        if (model_ != nullptr) {
            attach(derived(), model_);
            model_->endInsertRows();
        }
    }

    void begin_remove(int first, int last) {
        if (model_ != nullptr) {
            model_->beginRemoveRows(model_index(), first, last);
        }
    }

    void end_remove() {
        if (model_ != nullptr) {
            model_->endRemoveRows();
        }
    }

    void data_changed() {
        const auto index = model_index();
        if (index.isValid()) {
            model_->dataChanged(index, index);
        }
    }

private:
    friend class TreeModel<Derived>;

    // Links the node and all its descendants to the model.
    static void attach(Derived& node, TreeModel<Derived>* model) {
        node.model_ = model;
        for (auto& child : node.children()) {
            attach(*child, model);
        }
    }

    Derived& derived() { return static_cast<Derived&>(*this); }
    const Derived& derived() const { return static_cast<const Derived&>(*this); }

    TreeModel<Derived>* model_ = nullptr;
};

}  // namespace agentic_cmake::model
