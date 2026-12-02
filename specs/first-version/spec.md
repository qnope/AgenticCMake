# Spec: first-version

Status: approved

## Goal
First version of the Agentic CMake application: the user opens a `CMakeLists.txt`, with an optional build folder, and the app shows, read-only, the tree of the project's directories and targets, the dependency graph between the targets (QGraphicsView / QGraphicsScene), the `CMakeLists.txt` of the selected directory or target, and the variables of the `CMakeCache.txt`.
The directories and targets come from the CMake File API (`codemodel-v2` JSON reply in the build folder, read with nlohmann-json), and the variables from the build folder's `CMakeCache.txt`.
Build: the repository gets its `CMakeLists.txt` (CMake 4.5, C++26 modules, every setting on a target, only `CMAKE_AUTOMOC`/`AUTOUIC`/`AUTORCC` and `option()` as globals), a `CMakePresets.json` whose `test` workflow preset configures Debug with ASan + UBSan and the vcpkg toolchain from `$VCPKG_ROOT`, builds, and runs ctest, and a `vcpkg.json` with `qtbase`, `gtest` and `nlohmann-json`. Conventions: every user-visible string goes through `tr()`; each panel is its own `.ui` file in `src/ui/` and its own widget class in `src/gui/`; `main_window.ui` only holds the menu bar, the central view and the docks.

## Behaviors
- B1: given the targets, directories and dependencies of a project, the project model gives each directory its source path, parent, subdirectories and targets, and each target its name, type, directory, dependencies and definition file and line.
- B2: given a `CMakeCache.txt`, the result is the list of its entries, each with its name, type, value and help string (the `//` comment lines just above it).
- B3: given a `CMakeCache.txt` with an entry `X-ADVANCED:INTERNAL=1`, the entry `X` is marked advanced.
- B4: given a `CMakeCache.txt`, the entries of type `INTERNAL` are not in the list.
- B5: given a folder whose `CMakeCache.txt` has `CMAKE_HOME_DIRECTORY` equal to the source folder, the folder is a valid build folder of this source.
- B6: given a folder without `CMakeCache.txt`, or whose `CMAKE_HOME_DIRECTORY` is another source folder, the folder is not a valid build folder of this source.
- B7: given a source folder whose `build/` subfolder is a valid build folder, the default build folder is `<source>/build`; else there is no default build folder.
- B8: given a build folder, writing the File API query creates `<build>/.cmake/api/v1/query/client-agentic-cmake/query.json` that requests `codemodel` version 2.
- B9: given a build folder with a File API reply, reading it gives the project model of B1: every directory with its source path, parent and subdirectories in `add_subdirectory` order, every target with its name, type, directory and the targets it depends on.
- B10: given a File API reply, each target's definition file and line are those of its `add_executable` / `add_library` / `add_custom_target` call (from the target's backtrace).
- B11: given a build folder without a File API reply, or with a malformed one, reading it gives an error that names the missing or malformed file.
- B12: given a valid build folder whose cache has `CMAKE_COMMAND=<cmake>`, the configure command is `<cmake> <build>`.
- B13: given no build folder, the configure command is `cmake -S <source> -B <source>/build`.
- B14: given a configure command that exits with a non-zero code, or a `cmake` that cannot be started, running it gives a failure with the command's output or the start error.
- B15: given targets and their dependencies, the layout puts each target with no dependency on the bottom row, and each other target on the row just above its highest dependency, so that every arrow points down.
- B16: given targets that depend on each other in a cycle, the layout still gives every target a row, and ends.
- B17: given a source folder and a valid build folder, loading the project writes the File API query, runs the configure command of B12, then returns the project model and the cache entries.
- B18: given a source folder and no build folder, loading the project uses the default build folder of B7 when there is one, else configures into `<source>/build` with the command of B13.
- B19: given a configure or reading failure, loading the project returns an error with the CMake output or the reading error, and no project.
- B20: given the open project dialog with a CMakeLists path that does not exist, the OK button is disabled.
- B21: given the open project dialog and an existing CMakeLists path, the build folder field is pre-filled with the default build folder of B7 when there is one, else left empty.
- B22: given the open project dialog with a non-empty build folder field that is not a valid build folder of the source (B6), the OK button is disabled and a message says why; an empty build folder field is accepted.
- B23: given the build folder "Browse…" dialog, only the folders that are a valid build folder of the source, or that can contain one (their subfolders), can be selected.
- B24: given a project model, the tree's root node is named after the source folder, and every other directory node is named after its directory (never `CMakeLists.txt`).
- B25: given a project model, the children of a directory node are its subdirectories in `add_subdirectory` order, then its targets sorted by name.
- B26: given a project model, the graph scene has one node per target, showing the target's name, with a color per target type (executable, static, shared, module, object, interface library, utility), placed by the layout of B15.
- B27: given a project model, the graph scene has one arrow per dependency, from the dependent target to the target it depends on.
- B28: given the graph view, the mouse wheel zooms in and out, and dragging the background pans the view.
- B29: given the CMake cache entries, the variables panel shows a read-only table with the columns Name, Value and Type, and the help string as the tooltip of the row.
- B30: given text in the variables filter field, the table shows only the entries whose name contains this text, ignoring case.
- B31: given the "Advanced" checkbox unchecked (its default), the table hides the advanced entries; checked, it shows them.
- B32: given a CMakeLists file, the central view shows its content read-only, in a monospace font, with a line-number gutter.
- B33: given CMake text in the central view, the highlighter gives distinct formats to command names, `${…}` variable references, quoted strings and `#` comments.
- B34: given a line number, the central view scrolls to this line and highlights it.
- B35: given a project opened from the menu File > Open…, the main window shows the tree in the left dock, the graph above the variables in the right docks, the root `CMakeLists.txt` in the central view, and the source folder name in the window title.
- B36: given the project is loading, the status bar says "Configuring…", and the window stays responsive.
- B37: given a loading failure, the main window shows an error dialog with the CMake output or the reading error, and keeps the previous project.
- B38: given a directory selected in the tree, the central view shows the `CMakeLists.txt` of this directory from its first line.
- B39: given a target selected in the tree, its graph node is selected and centered, and the central view shows its definition file at its definition line (B34).
- B40: given a target node clicked in the graph, the target is selected in the tree, and the central view shows its definition file at its definition line.

## Parts
- P1: Project model. Code: `AgenticCMake/src/model/project.cppm`. Behaviors: B1. Uses: None
- P2: CMake cache reader. Code: `AgenticCMake/src/cmake/cmake_cache.cppm`. Behaviors: B2, B3, B4. Uses: None
- P3: Build folder validation. Code: `AgenticCMake/src/cmake/build_folder.cppm`. Behaviors: B5, B6, B7. Uses: P2
- P4: File API query. Code: `AgenticCMake/src/cmake/file_api_query.cppm`. Behaviors: B8. Uses: None
- P5: File API reply reader. Code: `AgenticCMake/src/cmake/file_api_reply.cppm`. Behaviors: B9, B10, B11. Uses: P1
- P6: CMake configure runner. Code: `AgenticCMake/src/cmake/configure_command.cppm`, `AgenticCMake/src/cmake/configure_runner.cppm`. Behaviors: B12, B13, B14. Uses: P2
- P7: Graph layout. Code: `AgenticCMake/src/model/graph_layout.cppm`. Behaviors: B15, B16. Uses: P1
- P8: Project loader. Code: `AgenticCMake/src/model/project_loader.cppm`. Behaviors: B17, B18, B19. Uses: P1, P2, P3, P4, P5, P6
- P9: Open project dialog. Code: `AgenticCMake/src/ui/open_project_dialog.ui`, `AgenticCMake/src/gui/open_project_dialog.cppm`, `AgenticCMake/src/gui/build_folder_filter.cppm`. Behaviors: B20, B21, B22, B23. Uses: P3
- P10: Project tree panel. Code: `AgenticCMake/src/ui/project_tree_panel.ui`, `AgenticCMake/src/gui/project_tree_panel.cppm`, `AgenticCMake/src/gui/project_tree_model.cppm`. Behaviors: B24, B25. Uses: P1
- P11: Dependency graph panel. Code: `AgenticCMake/src/ui/dependency_graph_panel.ui`, `AgenticCMake/src/gui/dependency_graph_panel.cppm`, `AgenticCMake/src/gui/dependency_graph_scene.cppm`, `AgenticCMake/src/gui/graph_view.cppm`. Behaviors: B26, B27, B28. Uses: P1, P7
- P12: Variables panel. Code: `AgenticCMake/src/ui/variables_panel.ui`, `AgenticCMake/src/gui/variables_panel.cppm`, `AgenticCMake/src/gui/variables_model.cppm`. Behaviors: B29, B30, B31. Uses: P2
- P13: CMakeLists view. Code: `AgenticCMake/src/ui/cmake_file_view.ui`, `AgenticCMake/src/gui/cmake_file_view.cppm`, `AgenticCMake/src/gui/cmake_highlighter.cppm`. Behaviors: B32, B33, B34. Uses: None
- P14: Main window and entry point. Code: `AgenticCMake/src/ui/main_window.ui`, `AgenticCMake/src/gui/main_window.cppm`, `AgenticCMake/src/app/main.cpp`. Behaviors: B35, B36, B37, B38, B39, B40. Uses: P8, P9, P10, P11, P12, P13

## Out of scope
- The properties of the targets (sources, compile options, include directories, ...).
- Editing the variables, or editing the `CMakeLists.txt` (the central view is read-only).
- The AI prompt panel, the API keys and the providers.
- The "CMake info" panel of the prototype.
- Imported and external targets (`Qt6::Widgets`, ...): the File API codemodel lists only the project's own targets.
- Reading or updating `vcpkg.json` of the opened project.
- Evaluating the `CMakeLists.txt` without CMake (the app's own CMake parser).
- Reloading or watching the files for changes, recent files, saving the dock layout.

## Test command
`cmake --workflow --preset test`
