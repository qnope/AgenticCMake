# Summary: target-definition-line

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Definition of a target from its backtrace | 2 | 16m 41s | 6m 47s | 1m 22s | 8m 32s |
| T2 | Highlight the whole definition call | 3 | 20m 55s | 7m 35s | 1m 56s | 11m 24s |

Total time: 20m 55s, from the first start to the last done.

## Why the reviewer rejected
None: the reviewer approved every task at its first review.

## Why the user rejected
- A deferred call's marker frame was taken as the definition: T1 (1 time). The real tester saw targets created by a deferred call (a `cmake_language(DEFER ...)` call, and the utility target that Qt defers) get line -1 from CMake's pseudo-frame, while the spec expects definition_line 0 for B3; B1/A1 and B2/A2 were correct.
- The app built with the sanitizers aborted on a bug that was already there, outside the task's diff: T2 (2 times). The real tester saw an AddressSanitizer stack-use-after-scope as soon as a project loaded (a range-for over a member of a temporary `std::optional`), then, once that was fixed, an UBSan error on File > Quit (an event filter calling `viewport()` on a partly destroyed graph view); A1, A2, A3, B4, B5 and B6 worked as the spec expects.
