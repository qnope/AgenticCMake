# Spec: edit-variables

Status: approved

## Goal
The variables panel lets the user edit the values of the CMake cache entries: a `BOOL` entry is a checkbox in its Value cell (`Qt::CheckStateRole`), an entry with a `STRINGS` property is a combo box whose entries each have a checkbox, and every other entry is a line edit. The edits stay pending (shown in bold) until the user clicks "Configure", which reconfigures the build folder with `cmake -D NAME:TYPE=VALUE` and reloads the project, or "Cancel", which forgets them.
Every user-visible string goes through `tr()`; the buttons are in `variables_panel.ui`; the editors are created by an item delegate of the table view, never by item widgets.

## Behaviors
- B1: given a `CMakeCache.txt` with `X:STRING=Debug` and `X-STRINGS:INTERNAL=Debug;Release;MinSizeRel`, the result is that the entry `X` has the strings `Debug`, `Release`, `MinSizeRel` (in this order), and no entry `X-STRINGS` is listed; an entry without such a line has no strings.
- B2: given a build folder, its cache and the changes `A:BOOL=ON` and `B:STRING=a b`, the result is the configure command `<CMAKE_COMMAND of the cache>` with the arguments `-DA:BOOL=ON`, `-DB:STRING=a b`, `<build folder>`, in this order; with no change, the arguments are only `<build folder>`.
- B3: given `load_project` called with an existing build folder and changes, the result is that the runner receives the configure command with the `-D` arguments of the changes, then the project and the cache are read again from the build folder.
- B4: given a `BOOL` entry, the result is that its Value cell is user-checkable and not text-editable, its `Qt::CheckStateRole` is `Checked` when the value is true for CMake (`ON`, `TRUE`, `YES`, `Y`, `1`, any case) and `Unchecked` otherwise; setting `Checked` gives the value `ON`, `Unchecked` gives `OFF`.
- B5: given a non-`BOOL` entry, the result is that its Value cell is editable, its `Qt::EditRole` is its value, and setting a text through `Qt::EditRole` changes the value; the Name and Type cells, and the `INTERNAL` entries (`CMAKE_COMMAND`, `CMAKE_HOME_DIRECTORY`), are never editable or checkable.
- B6: given an entry whose value was changed, the result is that the cells of its row are bold (`Qt::FontRole`), the model has pending changes, and the changes list it with its name, type and new value, in the order of the cache; given a value set back to its original value, the entry leaves the changes and is no longer bold; given "discard changes", every value comes back to its original and there is no pending change; given new entries, there is no pending change.
- B7: given an entry with strings, the result is that its Value cell gives them as a list through the choices role (`Qt::UserRole`); an entry without strings gives an empty list.
- B8: given the strings of an entry and its current value, the result is the items of the combo box: one per string, each checkable, only the one equal to the value checked; a value that is not among the strings is a first extra item, checked. Given a click on an item, the result is that this item is the only checked item and the new value is its text (one choice only).
- B9: given the variables panel, the result is that a double click on the Value cell of an entry with strings opens the combo box of B8, on another non-`BOOL` entry opens a line edit, and a click on the checkbox of a `BOOL` entry toggles it; the "Configure" and "Cancel" buttons are enabled only while there are pending changes, and "Cancel" discards them.
- B10: given pending changes and a click on "Configure", the result is that the main window reconfigures the current project in the background with these changes (same source and build folder), then shows the new project and cache with no pending change; if cmake fails, the error box is shown and the pending changes are kept.

## Parts
- P1: Cache strings. Code: `AgenticCMake/src/cmake/cmake_cache.h`, `AgenticCMake/src/cmake/cmake_cache.cpp`. Behaviors: B1. Uses: None
- P2: Configure with changes. Code: `AgenticCMake/src/cmake/configure_command.h`, `AgenticCMake/src/cmake/configure_command.cpp`, `AgenticCMake/src/loader/project_loader.h`, `AgenticCMake/src/loader/project_loader.cpp`. Behaviors: B2, B3. Uses: None
- P3: Editable variables model. Code: `AgenticCMake/src/model/variables_model.h`, `AgenticCMake/src/model/variables_model.cpp`, `AgenticCMake/src/model/table_model.h`. Behaviors: B4, B5, B6, B7. Uses: P1
- P4: Choice list of the combo box. Code: `AgenticCMake/src/gui/choice_list.h`, `AgenticCMake/src/gui/choice_list.cpp`. Behaviors: B8. Uses: None
- P5: Editors, buttons and reconfigure. Code: `AgenticCMake/src/ui/variables_panel.ui`, `AgenticCMake/src/gui/variable_delegate.h`, `AgenticCMake/src/gui/variable_delegate.cpp`, `AgenticCMake/src/gui/variables_panel.h`, `AgenticCMake/src/gui/variables_panel.cpp`, `AgenticCMake/src/gui/main_window.h`, `AgenticCMake/src/gui/main_window.cpp`. Behaviors: B9, B10. Uses: P2, P3, P4

## Out of scope
- Spin boxes or validators for numeric values: every non-`BOOL` entry without strings is a plain line edit.
- Editing the `CMakeLists.txt` (`option()` or `set(CACHE)` defaults): changes go only to the cache.
- Adding or removing cache entries, and a "Browse…" button for `PATH` / `FILEPATH` entries.

## Test command
`cmake --workflow --preset test`
