# Summary: external-dependencies

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | External flag of the model | 1 | 2m 01s | 1m 00s | 18s | 43s |
| T2 | Read the external dependencies from the File API | 3 | 22m 55s | 12m 36s | 5m 30s | 4m 49s |
| T3 | External dependencies folder of the project tree | 1 | 13m 17s | 8m 54s | 1m 26s | 2m 57s |
| T4 | External color of the graph | 1 | 13m 59s | 8m 54s | 1m 26s | 3m 39s |
| T5 | Hide the external dependencies | 1 | 12m 15s | 8m 53s | 1m 26s | 1m 56s |
| T6 | Show external dependencies checkbox | 2 | 10m 52s | 4m 50s | 2m 40s | 3m 22s |

Total time: 27m 02s, from the first start to the last done.

## Why the reviewer rejected
- An in-source build was not handled, so every target counted as external: T2 (1 time). The reviewer asked to apply the "inside the build folder" rule only when the build folder is not the source folder or one of its parents, so the project no longer loads empty (B1), with a test where the build folder equals the source folder.

## Why the user rejected
- An external target that only came in transitively was listed as a dependency: T2 (1 time). The real tester saw a project target depend on an external target it never links directly (taken from the build-order dependencies), while the spec expects such a target to stay out of the project and only links from linkLibraries or interfaceLinkLibraries to count (B4, A1).
- The app crashed when the dependency graph panel was destroyed: T6 (1 time). The real tester saw the sanitized build abort with a UBSan error when the panel was torn down (the bug was already on the main checkout), while closing the panel or the app must not crash.
