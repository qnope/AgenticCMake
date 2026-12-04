# Summary: read-only-mode

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Expand variable references | 1 | 42m 28s | 24m 16s | 1m 54s | 16m 18s |
| T2 | Parse the command calls of a CMake file | 1 | 8m 51s | 5m 59s | 46s | 2m 06s |
| T3 | Evaluate if() conditions | 3 | 19m 00s | 7m 34s | 3m 35s | 7m 51s |
| T4 | Conditional flag of a target | 1 | 1h 24m | 24m 16s | 1m 54s | 58m 00s |
| T5 | Turn a URL into raw CMakeLists URLs | 1 | 44m 21s | 24m 15s | 1m 54s | 18m 12s |
| T6 | Read project files from disk or HTTP | 2 | 19m 05s | 11m 28s | 2m 00s | 5m 37s |
| T7 | Read a project without cmake | 10 | 3h 52m | 3h 25m | 16m 43s | 10m 59s |
| T8 | Read-only Variables panel | 1 | 1h 24m | 24m 15s | 1m 54s | 58m 04s |
| T9 | Show conditional targets | 2 | 22m 16s | 12m 10s | 3m 12s | 6m 54s |
| T10 | Open read-only / remote dialog | 2 | 58m 01s | 35m 57s | 2m 40s | 19m 24s |
| T11 | Show a CMakeLists view from a text | 1 | 47m 14s | 24m 13s | 1m 54s | 21m 07s |
| T12 | Open a project read-only from the main window | 3 | 18m 30s | 8m 09s | 1m 53s | 8m 28s |

Total time: 5h 35m, from the first start to the last done.

Note: T4 and T8 were recorded done with the progress tool's own functions, as the user chose (their code was merged, but a re-run of `done` was refused after one failed root test run). The tests ran locally with Qt 6.4, GCC 14 and CMake 4.5 through a shim for `cmake --workflow --preset test`, because the container could not download vcpkg packages or Qt 6.10.

## Why the reviewer rejected
- A CMake rule was implemented differently from real CMake: T3 (1 time), T7 (4 times). The remarks asked to follow CMake 4.5 exactly: read AND and OR left to right with the same precedence (B4), drop an unquoted argument that expands to nothing, keep the current scope on unset(X PARENT_SCOPE), make unset(X CACHE) remove only the cache value, replace the cache value on FORCE, and bring a child directory's cache unsets and forced cache sets back to the parent.
- A variable that an undecided branch sets was treated as certain: T7 (1 time). The remarks asked that a variable set, changed or unset in an undecided branch become unknown after endif(), so later conditions on it stay undecided and their targets conditional.
- Targets with an unknown name collapsed into one: T7 (2 times). The remarks asked for one target per call (B6) even when the name is raw text, with a fallback name unique per file and line, and for links resolved against the raw-named target of the same directory.
- A test expected the wrong behavior: T3 (1 time), T7 (1 time). The remarks asked to fix the expected values to what real CMake gives (left-to-right AND/OR, a normal variable kept after unset(B CACHE)).
- A file was over the 300-line limit: T7 (1 time). The remarks asked to move the scope tests to their own test file.

## Why the user rejected
- A condition or scope gave a different result than real CMake: T3 (1 time), T7 (2 times). The real tester saw if(NOT NOT X) decided while CMake rejects it (B4 expects Undecided for a malformed condition), a variable removed by unset() or by a child's unset(PARENT_SCOPE) still seen as defined, and a variable set only in a child directory left undecided in the parent (B8, B9).
- A value computed from an unknown variable was shown as decided: T7 (2 times). The real tester saw options, cache values, target names, library types, links and add_subdirectory()/include() paths built from a variable set in an undecided branch shown as certain or dropped; the spec expects them to stay unknown, conditional or listed as missing (B5, B6, B7, B8, B9, B10, B12, B13).
- An internal value was shown: T7 (1 time). The real tester saw an INTERNAL cache entry with a bogus value; the read-only mode should hide INTERNAL entries as the cmake-backed mode does.
- A crash on a folder path: T6 (1 time). The real tester saw the process abort when reading a folder; B16 expects the file's text or an error that names the path, never a crash.
- An error message did not say why: T6 (1 time), T10 (1 time). The real tester saw an HTTP 404 error with an empty reason, and a folder reported as "does not exist"; the message should say the cause (B20: a CMakeLists.txt is expected).
- An input the spec refuses was accepted: T10 (1 time). The real tester could confirm an existing file that is not a CMakeLists.txt; B20 accepts only an existing local CMakeLists.txt.
- Something on screen could not be seen or had no name: T9 (1 time), T12 (2 times). The real tester could not tell the dashed outline from the solid one in the High contrast palette (B19, A1), and saw the root row of the Project tree without a name for read-only and remote projects, also at a server root (B23).
