# Summary: edit-targets

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Command stack | 1 | 40m 06s | 33m 56s | 1m 59s | 4m 11s |
| T2 | Locked calls in the static reader | 1 | 43m 56s | 33m 55s | 1m 59s | 8m 02s |
| T3 | Call format | 2 | 1h 09m | 47m 12s | 13m 03s | 8m 59s |
| T4 | Target rewrite in a file | 1 | 46m 02s | 33m 54s | 1m 59s | 10m 09s |
| T5 | find_package edit | 2 | 1h 14m | 50m 18s | 4m 17s | 19m 48s |
| T6 | vcpkg manifest | 2 | 1h 13m | 47m 11s | 13m 03s | 13m 20s |
| T7 | Value edits of the pending project | 1 | 23m 38s | 11m 00s | 2m 19s | 10m 19s |
| T8 | Structure edits: rename, retype, create, delete | 2 | 31m 01s | 14m 00s | 9m 28s | 7m 33s |
| T9 | Link package dialog | 1 | 51m 15s | 33m 52s | 1m 59s | 15m 24s |
| T10 | Project writer | 2 | 38m 21s | 15m 03s | 6m 30s | 16m 48s |
| T11 | Edit and apply commands | 1 | 9m 36s | 5m 58s | 42s | 2m 56s |
| T12 | Variables on the command stack | 1 | 24m 35s | 10m 59s | 2m 19s | 11m 17s |
| T13 | Editable details model | 3 | 18m 16s | 12m 29s | 1m 54s | 3m 53s |
| T14 | New target dialog | 1 | 22m 38s | 12m 17s | 1m 48s | 8m 33s |
| T15 | Target panel edit controls | 2 | 29m 34s | 18m 40s | 5m 05s | 5m 49s |
| T16 | New project | 4 | 1h 14m | 31m 35s | 19m 08s | 23m 31s |
| T17 | Main window: Edit menu and tree actions | 2 | 40m 06s | 19m 30s | 12m 07s | 8m 29s |

Total time: 4h 08m, from the first start to the last done.

## Why the reviewer rejected
- Whole files reformatted outside the task, past the size limits: T13 (1 time). The reviewer asked to restore the repo's original formatting so that only the task's changes show in the diff, and to split the code (move the in-place merge to its own file, split the longest function) so each file stays under 300 lines and each function under 40.

## Why the user rejected
- Values that need quoting were written unquoted: T3 (1 time). The real tester saw calls with a value holding `\`, `#` or whitespace written bare, so real cmake failed to parse them or split one value in two; the written calls must be valid CMake, with any such value quoted and escaped.
- A malformed input file crashed the app: T6 (1 time). The real tester saw the program abort on a broken vcpkg.json and on a top-level array, from a JSON library exception leaking out; the functions must report the error through their return type, with tests for invalid JSON and a non-object root.
- A refused edit printed a Qt warning: T8 (1 time), T16 (1 time). The real tester saw each refusal (empty name, invalid subdirectory, empty project name) also print a `QString::arg: Argument missing` warning, because messages without `%1` were still given an argument; a refusal must give only its error message, with no warning.
- A written change gave a project that does not configure: T10 (1 time), T17 (1 time). The real tester saw a rename (or delete) keep a locked call that names the old target, and an applied new library of a non-INTERFACE type with no sources fail the background reconfigure in a misleading "Cannot open project" box (A1); every change the app writes must give a project that resolves and reloads.
- The view lost its state after an edit: T13 (1 time). The real tester saw the tree fold every category and lose the current index after a value edit, because the model removed and reinserted every row on each change; the user must see the edited row, bold, where it was, with the tree still expanded (B20, A1).
- An editor was too narrow for its value: T15 (1 time). The real tester saw the Visibility combo box cut its value to "PRIVA"; the user must read the visibility being edited with no clipped value (B23).
- A new project did not open: T16 (1 time). The real tester saw File > New project write the files, then refuse to open them because the build folder had no CMakeCache.txt yet; the new project must open like File > Open, with its build folder configured, and a test must cover opening a freshly written project (B27, A1).
- Use after free crashes: T17 (1 time). The real tester saw ASan heap-use-after-free on Open read-only (the Target panel redrew from an edit session already destroyed) and on a rename in the Target panel (the listener list grew while being iterated); the read-only project must load with every edit action disabled, and the rename must be pushed, shown bold and undoable, without crash (B24, A1).
