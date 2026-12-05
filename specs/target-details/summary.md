# Summary: target-details

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Target settings in the model | 1 | 19m 41s | 9m 27s | 50s | 9m 24s |
| T2 | Declared settings read by the static reader | 3 | 31m 20s | 20m 28s | 2m 27s | 8m 25s |
| T3 | Effective settings read from the File API | 1 | 15m 43s | 11m 08s | 48s | 3m 47s |
| T4 | Declared settings in the normal mode | 2 | 16m 12s | 9m 41s | 2m 00s | 4m 31s |
| T5 | Target details model | 2 | 24m 58s | 15m 56s | 1m 39s | 7m 23s |
| T6 | Shared selection model | 1 | 23m 19s | 9m 26s | 50s | 13m 03s |
| T7 | Target panel and dock | 4 | 54m 08s | 25m 17s | 6m 17s | 22m 34s |

Total time: 2h 05m, from the first start to the last done.

## Why the reviewer rejected
None: the reviewer approved every task at its first review.

## Why the user rejected
- One written argument split into several broken values: T2 (2 times). The tester saw unquoted generator expressions with spaces cut at each space, and a definition like `DIR="${CMAKE_CURRENT_SOURCE_DIR}/.."` cut in two with its quotes dropped; B4 and B1 expect one value per argument, kept as written, as CMake does (A2).
- A variable expanded to a made-up value: T2 (1 time). The tester saw `${CMAKE_CURRENT_SOURCE_DIR}` expanded to the placeholder path `/static-reader-source/...`; B4 expects a known variable to take its real value, or to stay as written when the real value is not available.
- A target defined twice kept only its first definition: T4 (1 time). The tester saw a target defined in both branches of an `if()` declare only the source of the first branch, which cmake does not build; B7 expects the declared settings to match what is written for the target of that name.
- A user-visible string not translated: T5 (1 time). The tester saw the column headers "Value" / "Visibility" looked up under another translation context, so they stay untranslated; B8 expects every user-visible string to go through tr() with one context for all strings of the model.
- The panel showed missing data as if it were known or present: T7 (1 time). The tester saw an external target in read-only mode shown as "Type: Utility" with an empty "Defined in:", and an empty "Effective" section with nothing under it; B10 and A2 expect the panel not to claim a type or file it does not know, and to drop a section with no non-empty category.
- The graph did not follow the shared selection: T7 (2 times). The tester saw the old node still highlighted after a directory click, and no node selected after a theme change or an external-dependencies toggle; A1 expects tree, graph and panel to share one current index, and the rebuilt graph to select its node again.
- Text and controls hard to read in the dark and high-contrast themes: T7 (2 times). The tester saw a pale definition-line highlight, fixed syntax colors and line numbers with too low contrast, and dock buttons drawn as dark filled squares; the CMakeLists view and the docks must stay readable in every theme once a target is picked.
