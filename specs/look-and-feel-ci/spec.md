# Spec: look-and-feel-ci

Status: approved

## Goal
The look of the application is parameterizable: it ships three palettes
(Dark, taken from `prototype/main-window.html`, Light and High contrast), the
user picks one in a `View > Theme` menu, it applies live and is restored at the
next start. Dependency graph nodes are colored by target type with the colors
of the current palette. A GitHub Actions CI builds and tests the project on
Linux, macOS and Windows, and a tag `v*` publishes the packaged application in
a GitHub Release. The number of `#include` in the project is reduced to the
minimum.

Build system and conventions (not testable as behaviors):
- CI: `.github/workflows/ci.yml`, matrix Linux / macOS / Windows, vcpkg cache,
  runs the `test` workflow preset (ASan + UBSan) on each push and pull request.
- CD: `.github/workflows/release.yml`, on a tag `v*`, builds Release, packages
  the app per OS (CPack) and attaches the packages to a GitHub Release.
- Includes: every Qt header is included only in the wrapper modules of
  `AgenticCMake/src/qt/` (`qt.core`, `qt.gui`, `qt.widgets`); other modules and
  tests `import` them. Every standard header is replaced by `import std;`.
  The only `#include` left are the ones that cannot be modules: generated
  `ui_*.h`, `gtest/gtest.h`, `nlohmann/json.hpp`, OS headers (POSIX / Win32).
  `tools/count_includes.py` lists the remaining `#include` and fails on any
  include outside this allowed list; the CI runs it.
- The palette menu entries are defined in `main_window.ui`; names go through `tr()`.

## Behaviors
- B1: given the list of built-in palettes, the result is, in order, Dark, Light
  and High contrast, each with a translatable display name and a stable id
  (`dark`, `light`, `high-contrast`).
- B2: given the Dark palette, the result has the prototype colors: window
  #1e1f22, panel/base #2b2d30, text #dfe1e5, muted #8c9096, border #3c3f44,
  accent #4c8dff, selection #2e436e.
- B3: given the Dark palette, the target type colors are: executable #4c8dff,
  static library #3fb68b, shared library #e0a030, interface library #a77bf3,
  module library #e06c9f, imported or unknown #7d838c.
- B4: given the Light palette, the result has a light window color, a dark text
  color, and text/window contrast ratio of at least 4.5:1.
- B5: given the High contrast palette, the result has a black window, white
  text, a text/window contrast ratio of at least 7:1, and six distinct target
  type colors.
- B6: given any built-in palette, every one of its six target type colors is
  distinct and has a contrast ratio of at least 3:1 against its window color.
- B7: given a palette, the result is a `QPalette` whose Window, Base, Text,
  WindowText, Highlight and disabled Text roles are the palette colors.
- B8: given a palette, the result is a stylesheet that contains its border and
  accent colors.
- B9: given a palette id, the result is the matching palette; given an unknown
  or empty id, the result is the Dark palette.
- B10: given a palette id saved in the settings, reading the settings returns
  this id; given no saved id, it returns `dark`.
- B11: given a dependency graph with targets of several types and a palette,
  the result is a scene where each node is filled with the palette color of
  its target type and its text uses the palette text color.
- B12: given the main window, the `View > Theme` menu lists the three palettes
  as exclusive checkable actions, the current palette checked.
- B13: given the user picks a palette in the `View > Theme` menu, the result is
  that the palette is applied to the application and the graph, and its id is
  saved in the settings.
- B14: given an application started with a saved palette id, the result is
  that this palette is applied at startup.
- B15: given a configure command on Windows, the result is that the configure
  runner starts `cmake`, waits for it and returns its exit code and output, as
  it does on POSIX (needed for the Windows CI).
- B16: given a source tree with only allowed `#include`, the result of
  `tools/count_includes.py` is exit code 0 and the list of includes per file;
  given one Qt or standard header `#include` outside `src/qt/`, the result is
  exit code 1 and the name of the file.

## Parts
- P1: Palettes. Code: `AgenticCMake/src/gui/palette.cppm`. Behaviors: B1, B2, B3, B4, B5, B6, B9. Uses: None
- P2: Theme rendering. Code: `AgenticCMake/src/gui/theme.cppm`. Behaviors: B7, B8. Uses: P1
- P3: Theme setting. Code: `AgenticCMake/src/settings/theme_setting.cppm`. Behaviors: B10. Uses: None
- P4: Colored graph scene. Code: `AgenticCMake/src/gui/dependency_graph_scene.cppm`. Behaviors: B11. Uses: P1
- P5: Theme menu and startup. Code: `AgenticCMake/src/gui/main_window.cppm`, `AgenticCMake/src/ui/main_window.ui`, `AgenticCMake/src/app/main.cpp`. Behaviors: B12, B13, B14. Uses: P1, P2, P3, P4
- P6: Windows configure runner. Code: `AgenticCMake/src/cmake/configure_runner_windows.cppm`. Behaviors: B15. Uses: None
- P7: Include checker. Code: `tools/count_includes.py`. Behaviors: B16. Uses: None

## Out of scope
- Following the OS dark/light setting automatically.
- User-defined palette files.
- New panels or features of the prototype not yet in the app (prompt panel, editor).
- Code signing and notarization of the release packages.

## Test command
`cmake --workflow --preset test`
