# Agentic CMake

Agentic CMake is a UI-oriented CMake configuration tool. The user opens a
`CMakeLists.txt` and the application shows everything in it: all targets, the
dependency graph between them, and the files each target handles. The user can
edit the `CMakeLists.txt` directly from the UI, or describe a change in a prompt
panel and let an AI apply it.

The application must be reusable: a project that includes this repository from
its own CMake can build Agentic CMake alongside its own applications or
libraries. Keep the app's targets self-contained and free of assumptions about
being the top-level project.

## Rules for CMake (both this repo's build and the CMake the app generates)

Every setting is attached to a target, never to a global variable:

- Compile options, definitions, include directories: `target_*`
- Linked libraries: `target_link_libraries`, per target
- C++ standard: `target_compile_features` / target properties, per target

Only two exceptions are allowed as globals:

- `CMAKE_AUTOMOC` (and `AUTOUIC` / `AUTORCC` if needed)
- User-facing `option()` switches

Sources are listed by name, never globbed:

- No `file(GLOB)` or `file(GLOB_RECURSE)`, with or without `CONFIGURE_DEPENDS`
- One `CMakeLists.txt` per directory, which lists the files of that directory
  by name with `target_sources`; a file that is not listed is not built
- Each `src/` folder is its own target

In this repo, the build settings shared by every target (C++26, warnings as
errors, the sanitizers behind the option `AGENTIC_CMAKE_SANITIZERS`) live in
the INTERFACE target `AgenticCMake::options` of
`AgenticCMake/config/CMakeLists.txt`. Every target links it `PRIVATE`, so a
parent project's targets never get these flags; a new build setting goes in
that target, never in a target of its own, in `CMakePresets.json` or in a
`CMAKE_*_FLAGS*` variable. Compiler differences use generator expressions.

Any change the app writes into a user's `CMakeLists.txt` must follow the same
target-oriented rules.

A target change may also update the project's `vcpkg.json`: when the app links
a target to a package that vcpkg provides, it adds that package to the
`dependencies` of `vcpkg.json` if it is not there yet, so the
`find_package` + `target_link_libraries` pair always resolves. Conversely, when
a change removes the last target that links a vcpkg package, the app removes
that package from `vcpkg.json` (and the now-unused `find_package`).

## Technologies

- **C++26**, with header (`.h`) and source (`.cpp`) files, no C++ modules
  - each `src/` folder has one `fwd_decls.h` that forward-declares its types
    and the Qt classes it uses; a header includes it instead of a full header
    wherever a declaration is enough, full headers go in the `.cpp` files
  - two precompiled headers, each its own small target reused with
    `target_precompile_headers(REUSE_FROM)`: standard + Qt Core (`cmake`, `loader`,
    `model`, `settings` and their tests), and standard + Qt Core + Qt Widgets
    (`gui`, `app` and the gui tests)
- **CMake 4.5**
- **Qt6** – every user-visible string goes through `tr()` for translation
- **Qt Designer** – all UI is defined in `.ui` files; no widget layout in code
- **vcpkg** for dependencies
- **Sanitizers** (ASan + UBSan) behind `AGENTIC_CMAKE_SANITIZERS`, always ON for tests (test presets)
- **Presets**: `debug` (Debug, tests, no sanitizers), `release` (Release, no
  tests, packaged with CPack into `build/packages`), `test` / `test-windows`
  (Debug with sanitizers, used by CI); each is a workflow preset
  (`cmake --workflow --preset <name>`) building in `build/<name>`
- **GoogleTest** for tests

## Tests

- Tests run headless: they never create a `QWidget` or a `QApplication`, never
  call `show()`, and never open a window.
- Test models and pure functions, not widgets: move the logic out of a widget
  into a function or a model that the widget calls, and test that.
- When a test needs Qt, it uses the single `QCoreApplication` created in the
  `main.cpp` of the test executable, never one per test.
- Each test executable is registered with `agentic_cmake_add_gtest` of
  `tests/CMakeLists.txt` (plain `add_test`, one ctest entry per executable and
  one for its slow tests), never `gtest_discover_tests`: one process per test
  made ctest ten times slower.
- ctest runs the tests in parallel (`execution.jobs` of the test presets): a
  test that writes on disk uses its own folder, named after the test, never a
  path that another test also writes.
- Each test runs in under 1 ms. A test that cannot (real `cmake`, a process,
  files on disk) gets the ctest label `slow` with a `TIMEOUT`, and a comment in
  `tests/CMakeLists.txt` that says why.

## UI

Keep every UI simple and split into small pieces:

- Each panel (target list, dependency graph, file list, prompt panel, ...) is
  its own small `.ui` file and its own widget class in `gui/`.
- `main_window.ui` stays simple: a menu bar, a central widget, and the panels
  placed in it (docks or splitters). It holds no panel content itself.
- When a `.ui` file grows, split it into smaller panels instead of nesting more
  widgets in it.
- Never use the item-based convenience widgets `QListWidget`, `QTreeWidget` or
  `QTableWidget`. Always use a view (`QListView`, `QTreeView`, `QTableView`)
  on a real model (`QAbstractItemModel` subclass) that exposes the data
  instead of copying it into widget items.

## AI prompt panel

- The user picks the AI provider (Claude, GPT, or any other); never hard-code one.
- Providers are configured with an API key.
- Exposing an MCP server so an AI can drive the app is a possible later step.

## Directory layout

```
/
├── AgenticCMake/
│   ├── src/
│   │   ├── app/      entry point (main), wiring of the other modules
│   │   ├── cmake/    CMake language: lexer, parser, writer that keeps formatting
│   │   ├── model/    project model: targets, sources, dependency graph
│   │   ├── loader/   loads a project: runs cmake, reads its File API reply into the model
│   │   ├── vcpkg/    reading and updating vcpkg.json
│   │   ├── ai/       prompt panel logic, provider abstraction, providers
│   │   ├── settings/ user settings, provider configuration, API key storage
│   │   ├── ui/       Qt Designer .ui files only
│   │   └── gui/      widgets and windows built on the .ui files of ui/
│   └── assets/     icons, translations, other resources
├── tests/
├── prototype/      throwaway prototypes (see the prototype skill)
├── specs/          specs of past features (new ones go in ~/specs/AgenticCMake/)
├── .github/        CI (GitHub Actions)
├── hooks/          Claude Code hooks
└── mcp-servers/    local MCP servers (tdd-progress)
```

Add other top-level directories only when needed.

Dependencies between `src/` folders go one way: `model` uses `cmake`, `loader`
uses both, and `cmake` knows nothing about `model` or `loader`; `cmake`,
`vcpkg`, `model` and `loader` know nothing about the UI or the AI, `ai` drives changes through `model`, and
only `gui` (and `app`) depend on Qt Widgets. `tests/` mirrors the `src/` folders.

## Code style

- Prefer value semantics over pointers and references.
- Return values instead of using output parameters.
- Aim for at most 40 lines per function and 300 lines per file.
- `PascalCase`: types, enumerators, constants.
- `snake_case`: functions, variables, data members.
- Prefer `std::` containers instead of Qt ones

## Development workflow

Features follow the tdd-loop workflow, through the project skills:

1. `tdd-elaborate` writes `~/specs/<project>/<feature>/spec.md` with the user
   (in the home folder, not in this repo; `<project>` is the name of the
   project root folder).
2. `tdd-plan` splits the approved spec into tasks and creates
   `~/specs/<project>/<feature>/progress.json`.
3. `tdd-implement` develops each task test-first and reviews it; when the spec
   asks for a real test, the whole feature is really tested once at the end.

A small task that needs no spec goes through `tdd-do`.

Bugs go through `tdd-bugfix`. Never edit `progress.json` by hand: use the
`tdd-progress` MCP tools. A Stop hook (`hooks/tdd_gate.py`) prevents finishing
while a started feature has unfinished tasks, a real test to do or failing
tests.
