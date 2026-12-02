# Summary: first-version

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Build skeleton and project model | 2 | 11m 39s | 10m 20s | 28s | 51s |
| T2 | CMake cache reader | 2 | 9m 49s | 7m 58s | 34s | 1m 17s |
| T3 | Graph layout | 1 | 8m 06s | 1m 27s | 12s | 6m 27s |
| T4 | File API reply reader | 5 | 16m 37s | 12m 34s | 1m 47s | 2m 16s |
| T5 | CMakeLists view | 3 | 15m 15s | 10m 07s | 1m 25s | 3m 43s |
| T6 | Project tree panel | 1 | 10m 21s | 8m 07s | 29s | 1m 45s |
| T7 | Build folder validation | 1 | 3m 25s | 1m 48s | 31s | 1m 06s |
| T8 | CMake configure runner | 1 | 4m 02s | 2m 01s | 25s | 1m 36s |
| T9 | Variables panel | 2 | 7m 15s | 3m 06s | 46s | 3m 23s |
| T10 | Dependency graph panel | 1 | 6m 19s | 2m 36s | 1m 26s | 2m 17s |
| T11 | Open project dialog | 2 | 10m 51s | 5m 02s | 1m 08s | 4m 41s |
| T12 | Project loader and File API query | 1 | 4m 17s | 2m 09s | 29s | 1m 39s |
| T13 | Main window and application | 2 | 14m 19s | 7m 40s | 1m 22s | 5m 17s |

Total time: 1h 00m, from the first start to the last done.

## Why the reviewer rejected
- A test checked a declaration, not a result of the code: T1 (1 time). The remarks asked to remove the test that checks the enum values are distinct.
- Build lines added twice: T4 (1 time). The remarks asked to keep one `find_package` / `target_link_libraries` pair and delete the duplicate.
- An error did not name the malformed file: T4 (2 times). The remarks asked that valid JSON of the wrong shape and an out-of-range `directoryIndex` give an error naming the index, codemodel or target file, as B11 requires.
- An error case had no test: T4 (2 times). The remarks asked for tests with a codemodel file of the wrong shape and a target whose `directoryIndex` is out of range (B11).

## Why the user rejected
- The spec contradicts itself: T2 (1 time). The real tester saw `CMAKE_COMMAND` and `CMAKE_HOME_DIRECTORY` dropped because they are INTERNAL (rule B4), while A1, B5 and B12 need their values. The human partner decided to keep these two entries although INTERNAL; the text of B4 in the spec is not updated yet.
- Data missing from the result: T4 (1 time). The real tester saw a link to an INTERFACE library missing from the target's dependencies, while A1, B9 and B27 expect every dependency.
- An error did not name the malformed file: T4 (1 time). The real tester got an error naming the reply folder with a raw nlohmann text for a target file of the wrong shape, while B11 expects the malformed file to be named.
- A result is not visible on screen: T5 (1 time). The real tester saw the view scroll to line 150 but the line had no visible highlight on macOS, while B34 and A1 expect it to be visibly highlighted.
- Content clipped or cut off at a normal window size: T9 (1 time), T11 (1 time), T13 (1 time). The real tester saw cut-off names and values in the variables table, squashed fields and a half-hidden message in the open dialog, and hidden columns and graph nodes in the main window, while A1, B22 and B29 expect readable content with nothing clipped.
- The library does not build in a consumer project with default settings: T11 (1 time). The real tester saw a consumer project using `add_subdirectory` with default `CXX_EXTENSIONS` fail to build the gui module, against the reusability rule of CLAUDE.md.

## Merge conflicts
- T5 (1 time, counted in its attempts): after passing real testing, its merge conflicted with T6 in `AgenticCMake/CMakeLists.txt` and `tests/CMakeLists.txt`, because both tasks added the same gui library and gui test target. The developer merged both sides, then T5 went through review and real testing again.
