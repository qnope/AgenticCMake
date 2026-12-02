# Spec: single-root-tree

Status: approved

## Goal
`TreeModel` holds a single invisible root node instead of a vector of all nodes. Each node knows its own children and parent, as required by a `NodeConcept`; a `NodeBase` (CRTP, friend of `TreeModel`) links a node to its model and offers `begin_insert`/`end_insert`, `begin_remove`/`end_remove` and `data_changed` that compute the node's `QModelIndex` by themselves, so any change made on a node notifies the views.
Conventions: children are owned as `std::vector<std::unique_ptr<Node>>`, the parent is a non-owning pointer (null for the root). Qt headers are wrapped in modules `agentic_cmake.qt.core` (`AgenticCMake/src/qt/core.cppm`, used by `model/`) and `agentic_cmake.qt.widgets` (`AgenticCMake/src/qt/widgets.cppm`, used by `gui/`), which export only what the files touched by this feature need; those files `import` them instead of `#include <Q...>`. Other files migrate later.

## Behaviors
- B1: given a type with `children()` returning its children and `parent()` returning a pointer to its parent, the result is that it satisfies `NodeConcept`; a type missing either does not (checked by `static_assert`).
- B2: given a `TreeModel<Node>` built by moving a root node, the result is `rowCount({})` equal to the root's number of children (the root is not a row), `rowCount(index)` equal to that node's number of children, and `parent(index(r, 0, p)) == p` at every level.
- B3: given a tree model, the result is that the node reached by an index is the very object moved in (same address), with no copy.
- B4: given a tree model and a role accessor, the result is `data(index, role)` returning the accessor's value for that node, and an invalid `QVariant` for other roles or an invalid index.
- B5: given a tree model and a predicate, the result is `find` returning the index of the first matching node in depth-first order, or an invalid index when none matches.
- B6: given a node in a model, adding a child through `begin_insert`/`end_insert` the result is one `rowsAboutToBeInserted` and one `rowsInserted` with that node's index as parent and the right row range, and the new child reachable through `index`.
- B7: given a node in a model, removing a child through `begin_remove`/`end_remove` the result is one `rowsAboutToBeRemoved` and one `rowsRemoved` with that node's index as parent and the right row range, and `rowCount` decreased.
- B8: given a node in a model whose value changes, calling `data_changed()` on it the result is one `dataChanged` whose top-left and bottom-right are that node's index.
- B9: given a node not yet in a model (or the root itself), calling the notification functions the result is no crash and no signal (for the root's own data change).
- B10: given a project and its source folder, the result is `ProjectTreeModel` built on the single-root tree showing the same tree as before (project folder, subdirectories, then targets sorted by name) and `find_target(name)` returning the target node.

## Parts
- P1: Qt wrapper modules. Code: `AgenticCMake/src/qt/core.cppm`, `AgenticCMake/src/qt/widgets.cppm`, `AgenticCMake/CMakeLists.txt`. Behaviors: None (convention). Uses: None
- P2: NodeConcept, NodeBase and single-root TreeModel. Code: `AgenticCMake/src/model/tree_node.cppm`, `AgenticCMake/src/model/tree_model.cppm`. Behaviors: B1, B2, B3, B4, B5, B6, B7, B8, B9. Uses: P1
- P3: Project tree model on the single-root tree. Code: `AgenticCMake/src/model/project_tree_model.cppm`, `AgenticCMake/src/gui/project_tree_panel.cppm`. Behaviors: B10. Uses: P1, P2

## Out of scope
- Editing the tree from the UI (setData, drag and drop).
- Migrating files not touched by this feature to the Qt wrapper modules.
- Changing `TableModel`.

## Test command
`cmake --workflow --preset test`
