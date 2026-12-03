# Spec: target-definition-line

Status: approved

## Goal
A click on a target in the project tree opens the `CMakeLists.txt` of the target's directory and highlights the call there that creates the target (`add_executable`, `add_library`, or a function such as `qt_add_executable` or a project helper), on every line of the call. Today the app takes the innermost frame of the File API backtrace, so a target created through a function opens the file of that function (Qt, vcpkg or a `.cmake` helper).
The definition is read from the target's `backtrace` and `backtraceGraph` in the File API reply: starting from the node of the target's backtrace, the loader follows the `parent` links until a node whose file is the `CMakeLists.txt` of the target's directory. The view stays read-only.

## Behaviors
- B1: given a target whose backtrace node is an `add_*` call made inside a function or macro (in a `.cmake` file of the project, or an absolute path outside it) that is called from the `CMakeLists.txt` of the target's directory, the result is that the target's `definition_file` is that `CMakeLists.txt` (source-relative, e.g. `app/CMakeLists.txt`) and its `definition_line` is the line of the call in it.
- B2: given a target whose backtrace node is the `add_*` call in the `CMakeLists.txt` of its directory, the result is that file and the line of that call (as today); for a target of the top directory (source path `.`) the file is `CMakeLists.txt`.
- B3: given a target with no `backtrace`, or whose backtrace has no frame in the `CMakeLists.txt` of its directory (for example a target created from another directory's file), the result is that its `definition_file` is the `CMakeLists.txt` of its directory and its `definition_line` is `0` (no line).
- B4: given the text of a CMake file and the 1-based line where a command call starts, the result is the last line of the call: the line of the `)` that closes its `(`, where nested `(` `)` of unquoted arguments count, and parentheses inside quoted arguments (`"..."` with `\"` escapes), bracket arguments (`[[...]]`, `[=[...]=]`), line comments (`# ...`) and bracket comments (`#[[...]]`) do not; a call on one line gives that line; a call never closed gives the last line of the text; a line `<= 0` or past the end of the text gives no result.
- B5: given a target with a definition line `N > 0` in a file whose call ends at line `M` (B4), the result is that `definition_location` gives the file, the first line `N` and the last line `M`; given a definition line `0`, it gives the file with no line to highlight; given an unknown target, it gives no location.
- B6: given a click on a target in the project tree of the real app, the result is that the central view shows the `CMakeLists.txt` of the target's directory, scrolled to the call, with every line from `N` to `M` highlighted; with no line (B3), the file is shown from its top with no highlight. A click on a directory is unchanged.

## Parts
- P1: Definition from the backtrace. Code: `AgenticCMake/src/loader/file_api_reply.cpp`. Behaviors: B1, B2, B3. Uses: None
- P2: Extent of a command call. Code: `AgenticCMake/src/cmake/call_extent.h`, `AgenticCMake/src/cmake/call_extent.cpp`. Behaviors: B4. Uses: None
- P3: Location and highlight of the definition. Code: `AgenticCMake/src/gui/main_window.h`, `AgenticCMake/src/gui/main_window.cpp`, `AgenticCMake/src/gui/cmake_file_view.h`, `AgenticCMake/src/gui/cmake_file_view.cpp`. Behaviors: B5, B6. Uses: P2

## Out of scope
- Editing the `CMakeLists.txt` from the view.
- Highlighting the other calls on the target (`target_sources`, `target_link_libraries`, ...).
- Targets of external dependencies (imported targets), which have no definition in the project.

## Test command
`cmake --workflow --preset test`
