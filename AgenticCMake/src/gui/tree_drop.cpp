#include "gui/tree_drop.h"

#include <string>

#include <QModelIndex>

#include "model/project_tree_model.h"

namespace agentic_cmake::gui {

using model::ProjectTreeModel;

namespace {

bool is_folder(const QModelIndex& node) { return target_name(node).empty(); }

bool is_editable(const QModelIndex& node) { return node.data(ProjectTreeModel::EditableRole).toBool(); }

std::string value_of(const QModelIndex& node) {
    return node.data(ProjectTreeModel::ValueRole).toString().toStdString();
}

// Whether `node` is `folder` or lies under it.
bool is_inside(const QModelIndex& node, const QModelIndex& folder) {
    for (auto ancestor = node; ancestor.isValid(); ancestor = ancestor.parent()) {
        if (ancestor == folder) {
            return true;
        }
    }
    return false;
}

}  // namespace

// The top-level folder has no parent node; an alias and the external nodes are not editable.
bool can_drag(const QModelIndex& node, bool read_only) {
    return !read_only && node.isValid() && node.parent().isValid() && is_editable(node);
}

bool can_drop(const QModelIndex& dragged, const QModelIndex& over) {
    if (!over.isValid() || !is_folder(over) || !is_editable(over)) {
        return false;
    }
    return !is_folder(dragged) || !is_inside(over, dragged);
}

std::optional<TreeRequest> drop_request(const QModelIndex& dragged, const QModelIndex& over) {
    if (!can_drop(dragged, over)) {
        return std::nullopt;
    }
    return TreeRequest{.action = is_folder(dragged) ? TreeAction::MoveFolder : TreeAction::MoveTarget,
                       .value = value_of(dragged),
                       .destination = value_of(over)};
}

}  // namespace agentic_cmake::gui
