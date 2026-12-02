# Spec: models-and-headless-tests

Status: approved

## Goal
Replace the hand-written Qt models of `gui/` by two templated models in `model/` (a table and a tree) that own their data, so nothing is copied into the model; make every test run headless, with no window and almost instantly.
Conventions: `model/` links only `Qt6::Core` (never Gui/Widgets). `VariablesModel` and `ProjectTreeModel` become instantiations of the templates; the `gui/` subclasses of `QAbstractItemModel`/`QAbstractTableModel` are removed. All code uses `import std;` instead of `#include` of standard headers. Tests never construct or show a widget window: GUI logic is tested through the models and pure functions only; tests that need Qt get one `QCoreApplication` created in the `main.cpp` of the test executable (no `QApplication`, no `test_application.h`). Each test runs in under 1 ms, with rare documented exceptions.

## Behaviors
- B1: given a `TableModel<Row, Columns>` built by moving a `std::vector<Row>`, the result is `rowCount` equal to the vector size and `columnCount` equal to the number of columns, with the rows stored without copy (the model's row addresses are the moved vector's buffer).
- B2: given a table model and an index (row, column), the result is `data(DisplayRole)` returning the column accessor's value of that row, and `headerData` the column's translated title.
- B3: given a table model and an extra role accessor (e.g. tooltip), the result is `data(role)` returning that accessor's value; any other role returns an invalid `QVariant`.
- B4: given a table model with a row filter predicate, the result is that only the rows matching it are visible, and changing the predicate resets the model (`modelReset` emitted once).
- B5: given a table model whose rows are replaced by moving a new vector, the result is one `modelReset` and the new rows shown.
- B6: given a `TreeModel<Node>` built by moving a vector of nodes with parent links, the result is `rowCount(parent)` equal to the number of children, `index`/`parent` consistent (`parent(index(r, 0, p)) == p`), with the nodes stored without copy.
- B7: given a tree model and a node index, the result is `data(role)` returning the node accessor's value for that role.
- B8: given a tree model and a predicate, the result is `find` returning the index of the first matching node, or an invalid index when none matches.
- B9: given the cache entries, the variables model (table instantiation) shows Name, Value, Type columns, the help as tooltip, filters by name ignoring case and hides advanced entries unless asked.
- B10: given a project and its source folder, the project tree model (tree instantiation) shows directories then their targets sorted by name, and `find_target(name)` returns the target node.
- B11: given the test command run with no display available, the result is every test passing, no window opened, and each test under 1 ms except the documented slow ones.

## Parts
- P1: Table model template. Code: `AgenticCMake/src/model/table_model.cppm`. Behaviors: B1, B2, B3, B4, B5. Uses: None
- P2: Tree model template. Code: `AgenticCMake/src/model/tree_model.cppm`. Behaviors: B6, B7, B8. Uses: None
- P3: Variables model on the table template. Code: `AgenticCMake/src/model/variables_model.cppm`, `AgenticCMake/src/gui/variables_panel.cppm`. Behaviors: B9. Uses: P1
- P4: Project tree model on the tree template. Code: `AgenticCMake/src/model/project_tree_model.cppm`, `AgenticCMake/src/gui/project_tree_panel.cppm`, `AgenticCMake/src/gui/main_window.cppm`. Behaviors: B10. Uses: P2
- P5: import std everywhere. Code: all `.cppm`/`.cpp` of `AgenticCMake/src` and `tests` not changed by P1-P4, `AgenticCMake/CMakeLists.txt`. Behaviors: None (convention). Uses: None
- P6: Headless fast tests. Code: `tests/CMakeLists.txt`, `tests/gui/main.cpp`, `tests/gui/*_test.cpp`, removal of `tests/gui/test_application.h`. Behaviors: B11. Uses: P3, P4, P5

## Out of scope
- Editable models (setData), drag and drop.
- Changing what the panels display.

## Test command
`cmake --workflow --preset test`
