# Summary: edit-variables

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Editable variables model with cache strings | 1 | 12m 03s | 6m 39s | 1m 52s | 3m 32s |
| T2 | Configure with changes | 2 | 10m 42s | 6m 25s | 2m 05s | 2m 12s |
| T3 | Choice list of the combo box | 1 | 8m 25s | 5m 57s | 29s | 1m 59s |
| T4 | Editors, buttons and reconfigure | 2 | 13m 39s | 6m 09s | 1m 42s | 5m 48s |

Total time: 25m 44s, from the first start to the last done.

## Why the reviewer rejected
- Behavior added outside the spec, with a test for it: T2 (1 time). The remarks asked to remove the passing of changes as -D arguments to a fresh configure of a source with no build folder, and its test, because B2 and B3 cover only an existing build folder.

## Why the user rejected
- A failed Configure left the cache out of sync with the panel: T4 (1 time). The real tester saw that after a Configure failed and was cancelled, the panel showed the old value while the build folder's cache kept the failed value, so Configure stayed disabled and reopening the project failed; B10 / A3 expect that a failed Configure never leaves a cache the panel does not show and the user cannot fix from the app.
