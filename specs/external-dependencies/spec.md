# Spec: external-dependencies

Status: approved

## Goal
The app tells apart the dependencies that are not part of the project (imported targets such as the vcpkg packages found with `find_package`, targets of a directory outside the source folder or inside the build folder such as FetchContent, and libraries linked by name or path such as `m` or `/usr/lib/libz.so`) from the project's own targets. The dependency graph draws them in one "external" color of the palette, a checkbox "Show external dependencies" of the graph panel shows or hides them, and the project tree lists them in an "External dependencies" folder. Only the external dependencies that a project target links directly are shown, never the dependencies of an external dependency.
Every user-visible string goes through `tr()`; the checkbox is in `dependency_graph_panel.ui`.

## Behaviors
- B1: given a File API reply where a target of `abstractTargets` has `"imported": true` (for example `Threads::Threads` or a vcpkg package), the result is that this target is external; a target built by the project, in a directory of the source folder, is not external.
- B2: given a File API reply where a directory's source path is outside the source folder of the codemodel (`paths.source`), or inside its build folder (`paths.build`, for example `build/_deps/googletest-src`), the result is that this directory and every target defined in it are external.
- B3: given a project target whose `linkLibraries` holds an entry with a `fragment` and no `id` (`m`, `/usr/lib/libz.so`), the result is an external target named after the fragment, of type `Utility`, that the project target depends on; a fragment that is a flag (it starts with `-`) gives no target, and the same fragment linked by two targets gives one target only.
- B4: given external targets, the result is that they have no dependency, and that an external target which no project target (non-external) links directly is not in the project: with `app -> Qt6::Widgets -> Qt6::Core`, only `Qt6::Widgets` is listed.
- B5: given a project with external targets, the result is that the project tree has, as the last child of the project folder, a folder "External dependencies" holding the external targets sorted by name, and that the external directories and their targets are not shown anywhere else in the tree; with no external target, there is no such folder.
- B6: given any built-in palette (Dark, Light, High contrast), the result is that it has an `external` color that differs from its window color and from every target type color, and that the node of an external target is filled with this color whatever its type, with a readable label.
- B7: given a project, the result of hiding the external dependencies is the same project without its external targets, and without the dependencies of its targets on external targets.
- B8: given the dependency graph panel, the result is that the checkbox "Show external dependencies" is checked at start, unchecking it redraws the graph without the external targets (B7), checking it again draws them back, and the choice is kept when another project is loaded.

## Parts
- P1: External flag. Code: `AgenticCMake/src/model/project.h`, `AgenticCMake/src/model/project.cpp`. Behaviors: none of its own (the `external` field of `Directory` and `Target`, used by B1 to B8). Uses: None
- P2: Read external dependencies. Code: `AgenticCMake/src/loader/file_api_reply.h`, `AgenticCMake/src/loader/file_api_reply.cpp`. Behaviors: B1, B2, B3, B4. Uses: P1
- P3: External folder of the tree. Code: `AgenticCMake/src/model/project_tree_model.h`, `AgenticCMake/src/model/project_tree_model.cpp`. Behaviors: B5. Uses: P1
- P4: External color. Code: `AgenticCMake/src/gui/palette.h`, `AgenticCMake/src/gui/palette.cpp`, `AgenticCMake/src/gui/dependency_graph_scene.h`, `AgenticCMake/src/gui/dependency_graph_scene.cpp`. Behaviors: B6. Uses: P1
- P5: Hide external dependencies. Code: `AgenticCMake/src/model/external_filter.h`, `AgenticCMake/src/model/external_filter.cpp`. Behaviors: B7. Uses: P1
- P6: Show external checkbox. Code: `AgenticCMake/src/ui/dependency_graph_panel.ui`, `AgenticCMake/src/gui/dependency_graph_panel.h`, `AgenticCMake/src/gui/dependency_graph_panel.cpp`. Behaviors: B8. Uses: P4, P5

## Out of scope
- Showing the dependencies of an external dependency (for example what a vcpkg package links).
- Hiding the external dependencies in the project tree: the checkbox acts on the graph only, and its choice is not saved between two runs of the app.
- Telling apart the kinds of external dependencies (vcpkg, FetchContent, system library) with different colors, and a legend.
- Editing `vcpkg.json` or the `CMakeLists.txt` of the project.

## Test command
`cmake --workflow --preset test`
