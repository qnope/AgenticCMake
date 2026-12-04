# Spec: read-only-mode

Status: approved

## Goal
A read-only mode shows a CMake project without running `cmake` and without any build folder: the app reads the `CMakeLists.txt` files itself (a static reader), so it never writes anything in the project and never runs the project's CMake code. It opens a local `CMakeLists.txt`, or a remote one from a URL on any host (a GitHub or GitLab page URL is turned into its raw-file URL), downloading only the CMake files it reads, never the repository. The tree, the dependency graph, the CMakeLists view and the Variables panel show what the static reader finds, and nothing can be edited.
The mode is opened from its own dialog, File > "Open read-only / remote…", laid out in a new `open_read_only_dialog.ui`; the existing Open dialog does not change. Every user-visible string goes through `tr()`. The HTTP download uses Qt Network, in `loader/`. Tests never use the real network.

## Behaviors
- B1: given the text of a CMake file, the result is its list of command calls in order, each with its name (lower case), its arguments and its 1-based line; quoted arguments keep their spaces and escapes (`\"`, `\n`), bracket arguments (`[[...]]`, `[=[...]=]`) are kept as is, comments (`#`, `#[[...]]`) are skipped, and a call may span several lines.
- B2: given an unquoted argument holding `;` (for example `a;b` or `${LIST}` expanding to `a;b`), the result is one argument per list item; a quoted argument stays one argument.
- B3: given a text with variable references and a table of variables, the result is the text where `${NAME}` is replaced by the value of the variable, nested references (`${A_${B}}`) included, and a variable that the table does not hold is replaced by an empty string.
- B4: given the arguments of an `if()` and the variables, the result is true, false or undecided: constants (`ON`, `OFF`, `TRUE`, `FALSE`, `YES`, `NO`, `1`, `0`, `""`, `*-NOTFOUND`), variable names, `NOT`, `AND`, `OR`, parentheses, `DEFINED`, `STREQUAL`, `EQUAL`, `LESS`, `GREATER`, `LESS_EQUAL`, `GREATER_EQUAL` and `VERSION_LESS`, `VERSION_GREATER`, `VERSION_EQUAL` are evaluated with the CMake rules.
- B5: given a condition that uses a variable that the project's files never set (such as `WIN32`, `CMAKE_SYSTEM_NAME`, `Foo_FOUND`) or an operator not listed in B4 (`TARGET`, `EXISTS`, `MATCHES`, ...), the result is undecided, unless the rest of the condition decides it (`FALSE AND X` is false, `TRUE OR X` is true).
- B6: given a root `CMakeLists.txt` with `add_executable`, `add_library` (`STATIC`, `SHARED`, `MODULE`, `OBJECT`, `INTERFACE`, none meaning `STATIC`) and `add_custom_target`, the result is a project with one target per call, of the matching type, with its definition file and line.
- B7: given `target_link_libraries(app PRIVATE core Foo::Foo m)` where `core` is a target of the project, the result is that `app` depends on `core`, `Foo::Foo` and `m`; a name that is no target of the project (`Foo::Foo`, `m`), an `IMPORTED` library and a target of an `ALIAS` pointing to it are handled as in the external-dependencies feature (an external target, named after the link item, or the aliased target); the keywords `PUBLIC`, `PRIVATE`, `INTERFACE` and the generator expressions (`$<...>`) give no dependency.
- B8: given `add_subdirectory(lib)`, the result is that `lib/CMakeLists.txt` is read with a copy of the variables of its parent (what it sets does not change the parent), and the project has a directory `lib`, child of the root, holding the targets defined there; `include(cmake/warnings.cmake)` or `include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/warnings.cmake)` reads the file in the same scope; an `include` of a module name (`include(CTest)`) reads nothing.
- B9: given `set`, `unset`, `option`, `list(APPEND|PREPEND|REMOVE_ITEM)` and `project(name)`, the result is that later references and conditions see their values; `CMAKE_SOURCE_DIR`, `CMAKE_CURRENT_SOURCE_DIR`, `CMAKE_CURRENT_LIST_DIR`, `PROJECT_SOURCE_DIR`, `PROJECT_NAME` and `CMAKE_PROJECT_NAME` are set by the reader.
- B10: given `if()/elseif()/else()/endif()`, the result is that only the branch decided true is read; when a condition is undecided (B5), its branch and every following branch are read, and the targets they define are marked conditional.
- B11: given `function()`, `macro()`, `foreach()` and `while()` blocks, the result is that their bodies are skipped, and that calling a function or macro defined in the project does nothing.
- B12: given `option(NAME "help" ON)` and `set(NAME value CACHE TYPE "help")`, the result is one variable entry each, with its name, type (`BOOL` for an option), default value and help, in the order of reading; an ordinary `set()` gives no entry.
- B13: given an `add_subdirectory` or an `include` whose file cannot be read (missing locally, an HTTP error remotely), the result is that the project is still read without this file, and that the result lists the missing file with its error; a root `CMakeLists.txt` that cannot be read gives an error that names it.
- B14: given a URL, the result is the URL of the root `CMakeLists.txt` to download: `https://github.com/o/r` gives `https://raw.githubusercontent.com/o/r/HEAD/CMakeLists.txt`, `https://github.com/o/r/tree/b/sub` gives `.../o/r/b/sub/CMakeLists.txt`, `https://github.com/o/r/blob/b/sub/CMakeLists.txt` gives `.../o/r/b/sub/CMakeLists.txt`, the same shapes on `gitlab.com` give its `/-/raw/` URLs, another URL ending with `CMakeLists.txt` is kept, and another URL ending with `/` gets `CMakeLists.txt` appended.
- B15: given the URL of the root `CMakeLists.txt` and a path relative to the project root (`lib/CMakeLists.txt`), the result is the URL of this file next to the root (`.../o/r/b/lib/CMakeLists.txt`); a path that leaves the root (`../x`) gives an error.
- B16: given a local project root and a relative path, the local file reader returns the text of the file, or an error that names the path.
- B17: given an HTTP server that answers 200 with a text, the HTTP file reader returns this text; given 404, a timeout or no connection, it returns an error that names the URL.
- B18: given a variables model set read-only, the result is that no cell is editable or checkable; set back to editable, the cells behave as before.
- B19: given a conditional target, the result is that its node in the dependency graph has a dashed outline, and that its row in the project tree has the tooltip "Conditional: defined under a condition that cannot be decided without cmake"; a target that is not conditional keeps a solid outline and no such tooltip.
- B20: given the text typed in the "Open read-only / remote" dialog, the result is that the dialog can be accepted for an existing local `CMakeLists.txt` (picked with its Browse button or typed) or an `http://` or `https://` URL, and is refused, with a message that says why, for an empty text, a missing local file or another URL scheme; the dialog has no build folder field.
- B21: given the Variables panel in read-only, the result is that its Configure and Discard buttons are hidden and its model is read-only (B18); back to a normal project, they come back.
- B22: given a text and a name, the CMakeLists view shows this text (with its highlighting and line numbers) instead of reading a file from disk.
- B23: given File > "Open read-only / remote…" accepted with a local `CMakeLists.txt` or a URL, the result is that the window loads the static reader's project in the background, runs no `cmake` and creates no build folder, shows the tree, the graph, the variables of B12 and the root `CMakeLists.txt`, and its title ends with " (read-only)"; selecting a directory or a target shows the text of its file, as read by the static reader, at its definition line.
- B24: given a read-only open where files are missing (B13), the result is that the project opens and a warning box lists each missing file with its error; a root that cannot be read shows the error box and keeps the panels as they were.

## Parts
- P1: Command parser. Code: `AgenticCMake/src/cmake/command_parser.h`, `AgenticCMake/src/cmake/command_parser.cpp`. Behaviors: B1, B2. Uses: None
- P2: Variable expansion. Code: `AgenticCMake/src/cmake/variable_expansion.h`, `AgenticCMake/src/cmake/variable_expansion.cpp`. Behaviors: B3. Uses: None
- P3: Condition evaluation. Code: `AgenticCMake/src/cmake/condition.h`, `AgenticCMake/src/cmake/condition.cpp`. Behaviors: B4, B5. Uses: None
- P4: Conditional flag. Code: `AgenticCMake/src/model/project.h`, `AgenticCMake/src/model/project.cpp`. Behaviors: none of its own (the `conditional` field of `Target`, used by B10 and B19). Uses: None
- P5: Static reader. Code: `AgenticCMake/src/loader/static_reader.h`, `AgenticCMake/src/loader/static_reader.cpp`, `AgenticCMake/src/loader/static_commands.h`, `AgenticCMake/src/loader/static_commands.cpp`. Behaviors: B6, B7, B8, B9, B10, B11, B12, B13. Uses: P1, P2, P3, P4
- P6: Remote URL. Code: `AgenticCMake/src/loader/remote_url.h`, `AgenticCMake/src/loader/remote_url.cpp`. Behaviors: B14, B15. Uses: None
- P7: File readers. Code: `AgenticCMake/src/loader/file_fetcher.h`, `AgenticCMake/src/loader/file_fetcher.cpp`. Behaviors: B16, B17. Uses: P6
- P8: Read-only variables model. Code: `AgenticCMake/src/model/variables_model.h`, `AgenticCMake/src/model/variables_model.cpp`. Behaviors: B18. Uses: None
- P9: Conditional node in the graph. Code: `AgenticCMake/src/gui/dependency_graph_scene.h`, `AgenticCMake/src/gui/dependency_graph_scene.cpp`. Behaviors: B19 (graph). Uses: P4
- P10: Conditional tooltip in the tree. Code: `AgenticCMake/src/model/project_tree_model.h`, `AgenticCMake/src/model/project_tree_model.cpp`. Behaviors: B19 (tree). Uses: P4
- P11: Open read-only / remote dialog. Code: `AgenticCMake/src/ui/open_read_only_dialog.ui`, `AgenticCMake/src/gui/open_read_only_dialog.h`, `AgenticCMake/src/gui/open_read_only_dialog.cpp`. Behaviors: B20. Uses: None
- P12: Read-only Variables panel. Code: `AgenticCMake/src/gui/variables_panel.h`, `AgenticCMake/src/gui/variables_panel.cpp`. Behaviors: B21. Uses: P8
- P13: CMakeLists view from a text. Code: `AgenticCMake/src/gui/cmake_file_view.h`, `AgenticCMake/src/gui/cmake_file_view.cpp`. Behaviors: B22. Uses: None
- P14: Read-only open in the main window. Code: `AgenticCMake/src/ui/main_window.ui`, `AgenticCMake/src/gui/main_window.h`, `AgenticCMake/src/gui/main_window.cpp`. Behaviors: B23, B24. Uses: P5, P6, P7, P9, P10, P11, P12, P13

## Out of scope
- Running the bodies of `function()`, `macro()`, `foreach()` and `while()`, `FetchContent`, `ExternalProject`, and evaluating generator expressions: the targets they define are not shown.
- The source files of each target and anything that needs a configure (`find_package` results, the real cache, the compiler checks).
- Private repositories, tokens and authentication, and any host API (GitHub or GitLab API): only plain HTTP downloads of raw files.
- Editing anything in read-only: no Configure, no change of a variable, no change of a `CMakeLists.txt`; switching a read-only project to a normal one without opening it again.
- Caching the downloaded files between two runs of the app.

## Test command
`cmake --workflow --preset test`
