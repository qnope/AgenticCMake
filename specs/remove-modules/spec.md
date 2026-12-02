# Spec: remove-modules

Status: approved

## Goal
Remove C++ modules from the project, because they crash or fail on GCC 15,
Clang 21 + libstdc++ and MSVC 19.52, so the CI passes only on macOS. The code
goes back to classic header and source files, with forward declarations and
precompiled headers, and builds and tests on Linux, macOS and Windows.

Build system and conventions (not testable as behaviors):
- Every `.cppm` becomes a `.h` (declarations) and a `.cpp` (definitions); no
  `module`, `export module`, `import` or `import std` remains, and no
  `CXX_MODULE_STD`, `FILE_SET CXX_MODULES` or C++ module scanning setting in the
  CMake files. The Qt wrapper modules of `AgenticCMake/src/qt/` are deleted.
- One `fwd_decls.h` per `src/` folder (`cmake/`, `model/`, `settings/`, `gui/`,
  ...): it forward-declares the types of that folder and the Qt classes the
  folder uses. Headers include a `fwd_decls.h` instead of a full header wherever
  a declaration is enough; full headers go in the `.cpp` files.
- Two precompiled headers, each its own small target reused with
  `target_precompile_headers(REUSE_FROM)`: one with standard headers + Qt Core
  (used by `cmake`, `model`, `settings` and their tests), one with standard
  headers + Qt Core + Qt Widgets (used by `gui`, `app` and the gui tests).
  `model` and `settings` keep no Qt Widgets dependency.
- The include checker is removed: `tools/count_includes.py`, its tests and
  fixtures under `tests/tools/`, its ctest registration and its CI step.
- The Linux CI goes back to GCC 15 with libstdc++ (the prebuilt Qt ABI); the
  Clang 21 / apt.llvm.org setup is removed. `cmake/msvc_cxx26.cmake` stays
  (C++26 is still required) and the `import std` workaround in
  `graph_view` goes away with the modules.
- `CLAUDE.md`: the "modules for everything" line is replaced by this convention
  (headers, one `fwd_decls.h` per `src/` folder, two PCH, no modules).
- Target-oriented CMake rules of `CLAUDE.md` still apply.

## Behaviors
- B1: given the converted `cmake/`, `model/` and `settings/` code, the result is
  that every existing test of `tests/cmake/`, `tests/model/` and
  `tests/settings/` builds and passes unchanged in what it checks.
- B2: given the converted `gui/` and `app/` code, the result is that every
  existing test of `tests/gui/` builds and passes unchanged in what it checks,
  and the application starts with its main window, panels and saved theme.

## Parts
- P1: Core layer without modules. Code: `AgenticCMake/src/cmake/`, `AgenticCMake/src/model/`, `AgenticCMake/src/settings/`, `AgenticCMake/src/pch/core_pch.h`, `AgenticCMake/CMakeLists.txt`, `tests/CMakeLists.txt`, `CMakeLists.txt`, `CMakePresets.json`. Behaviors: B1. Uses: None
- P2: GUI layer without modules. Code: `AgenticCMake/src/gui/`, `AgenticCMake/src/app/main.cpp`, `AgenticCMake/src/pch/widgets_pch.h`, deletion of `AgenticCMake/src/qt/`. Behaviors: B2. Uses: P1

## Out of scope
- Any change of behavior of the application or of what the tests check.
- A new include-count rule or tool.
- Fixing the High contrast readability bug (separate `tdd-bugfix`).

## Test command
`cmake --workflow --preset test`
