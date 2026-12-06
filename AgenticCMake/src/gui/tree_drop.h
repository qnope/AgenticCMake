#pragma once

#include <optional>

#include "gui/fwd_decls.h"
#include "gui/project_tree_panel.h"

namespace agentic_cmake::gui {

// The rules of drag and drop in the project tree, on nodes of the project tree icons.

// Whether the node can be dragged: an editable target, or an editable folder other than the top-level folder, of
// a project that is not read-only; never an alias or an external node.
bool can_drag(const QModelIndex& node, bool read_only);

// Whether `dragged` can be dropped on `over`: an editable folder, which is neither the dragged folder nor one of
// its subfolders.
bool can_drop(const QModelIndex& dragged, const QModelIndex& over);

// The move asked when `dragged` is dropped on `over`: the target or folder to move and the folder path where it
// goes; none when the drop is refused.
std::optional<TreeRequest> drop_request(const QModelIndex& dragged, const QModelIndex& over);

}  // namespace agentic_cmake::gui
