# Summary: look-and-feel-ci

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Built-in palettes | 1 | 7m 09s | 4m 28s | 33s | 2m 08s |
| T2 | Theme rendering | 2 | 11m 19s | 7m 06s | 1m 12s | 3m 01s |
| T3 | Graph nodes colored by target type | 2 | 12m 29s | 6m 38s | 1m 14s | 4m 37s |
| T4 | Theme menu, saved setting and startup | 2 | 9m 04s | 4m 37s | 1m 08s | 3m 19s |
| T5 | Windows configure runner and CI/CD | 2 | 10m 37s | 5m 31s | 1m 44s | 3m 22s |
| T6 | Include checker | 3 | 9m 25s | 5m 21s | 1m 51s | 2m 13s |
| T7 | Reduce includes to the minimum | 2 | 8m 41s | 6m 04s | 1m 09s | 1m 28s |

Total time: 37m 34s, from the first start to the last done.

## Why the reviewer rejected
- Release workflow could not produce a package: T5 (1 time). The remarks asked for install(TARGETS) and include(CPack) per OS in the root CMakeLists.txt so that a v* tag makes a Release; B15 can only be checked by the Windows CI job, which never ran.
- Code or flags not portable across compilers and OSes: T5 (1 time), T7 (1 time). The remarks asked for a Windows preset with /fsanitize=address and no UBSan, chosen per OS in ci.yml, and for the standard <errno.h> instead of <sys/errno.h>.
- A test checked a convention, not a code result: T7 (1 time). The remarks asked to remove the ctest count_includes_project and let the CI step enforce the rule.

## Why the user rejected
- Text unreadable for lack of contrast: T2 (1 time), T3 (1 time). The real tester saw push buttons and dock title buttons black on black in High contrast and hard to read in Dark, and node labels at 1.74:1 to 3.18:1 on type-colored fills; B7, B8, A1 were otherwise correct and the fill colors were right.
- Saved theme not applied at startup: T4 (1 time). The real tester saw the app start dark after writing the light theme setting; this was later found to be the wrong settings domain, and no code change was needed.
- Missing path accepted without error: T6 (1 time). The real tester saw the include checker print total: 0 and exit 0 on a path that does not exist, where a missing path or a tree without sources must give an error.
- Checker scanned folders that are not project sources: T6 (1 time). The real tester saw it scan build/, specs/ and its own fixtures on the project root, so it could never pass; it must skip them.

## Open points
- Found in T4's final real test, outside this feature: in High contrast, the "Filter by name" placeholder and the "Advanced" check box cannot be seen on black.
- The GitHub CI on Linux, macOS and Windows and the release workflow have not run yet: nothing has been pushed. The Windows configure runner is only compiled and tested there.
