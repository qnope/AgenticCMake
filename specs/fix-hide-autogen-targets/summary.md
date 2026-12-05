# Summary: fix-hide-autogen-targets

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Leave out the targets that CMake provides (Qt autogen) | 2 | 6m 31s | 2m 15s | 1m 04s | 3m 12s |

Total time: 6m 31s, from the first start to the last done.

## Why the reviewer rejected
- A file was over the 300-line limit: T1 (1 time). The remarks asked to move a self-contained group of functions (the target-entry filtering) into its own small file listed in the folder's CMakeLists.txt, so the file is at most 300 lines.

## Why the user rejected
None: the real tester passed every task at its first real test.
