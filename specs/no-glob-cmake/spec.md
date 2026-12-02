# Spec: no-glob-cmake

Status: approved

## Goal
Replace every `file(GLOB ...)` of the build by explicit source lists: each
directory of `AgenticCMake/src/` and `tests/` has its own `CMakeLists.txt` that
lists its files by name with `target_sources`, and each `src/` folder is its own
target. The include cycle between `cmake/` and `model/` goes away by moving the
code that uses both (`file_api_reply`, `project_loader`) into a new folder and
target `src/loader/` (`agentic_cmake_loader`, alias `AgenticCMake::loader`),
which depends on `cmake` and `model`. `src/ui/CMakeLists.txt` lists the `.ui`
forms and adds their wrapped headers to `agentic_cmake_gui`. `CLAUDE.md` states
the rule: no globbing, one `CMakeLists.txt` per directory, sources listed by
name. All settings stay attached to targets; the build stays reusable from a
parent project.

## Behaviors
- B1: given a fresh configure and build, the result is the separate targets `agentic_cmake_cmake`, `agentic_cmake_model`, `agentic_cmake_loader`, `agentic_cmake_settings`, `agentic_cmake_gui` and `AgenticCMake`, all built without error.
- B2: given the target `agentic_cmake_cmake`, the result is that it links neither `model` nor `loader`, and no file of `src/cmake/` includes a header of `src/model/` or `src/loader/`.
- B3: given the target `agentic_cmake_model`, the result is that it links `cmake` but not `loader`, and no file of `src/model/` includes a header of `src/loader/`.
- B4: given the CMake files of the repository (outside `specs/`, `prototype/`, `.worktrees/` and build folders), the result is no `file(GLOB` and no `file(GLOB_RECURSE`.
- B5: given the test command, the result is one test executable per tests folder (`tests/cmake`, `tests/model`, `tests/loader`, `tests/settings`, `tests/gui`), each with its own `main.cpp` and single `QCoreApplication` when it needs Qt, and every existing test passes, with the same `slow` labels and timeouts as before.
- B6: given a new `.cpp` file dropped in a `src/` folder without being listed, the result is that it is not compiled.
- B7: given a parent project that does `add_subdirectory` on this repository, the result is that `AgenticCMake` builds alongside it.
- B8: given `CLAUDE.md`, the result is that its CMake rules forbid `file(GLOB)` (for this repo and for the CMake the app writes) and require one `CMakeLists.txt` per directory listing its sources by name.

## Parts
- P1: Source build and loader split. Code: `AgenticCMake/CMakeLists.txt`, `AgenticCMake/src/*/CMakeLists.txt`, `AgenticCMake/src/loader/file_api_reply.{h,cpp}`, `AgenticCMake/src/loader/project_loader.{h,cpp}`, `AgenticCMake/src/loader/fwd_decls.h`, includes in `gui/`. Behaviors: B1, B2, B3, B4, B6, B7. Uses: None
- P2: Test build. Code: `tests/CMakeLists.txt`, `tests/*/CMakeLists.txt`, `tests/*/main.cpp`, `tests/loader/` (moved tests). Behaviors: B5. Uses: P1
- P3: Rule in CLAUDE.md. Code: `CLAUDE.md`. Behaviors: B8. Uses: None

## Out of scope
- A ctest or tool that enforces the no-glob rule (the rule lives in `CLAUDE.md` only).
- Changing the CMake the app generates or parses (only the rule text is updated).
- Splitting the precompiled-header targets or changing their content.

## Test command
`cmake --workflow --preset test`
