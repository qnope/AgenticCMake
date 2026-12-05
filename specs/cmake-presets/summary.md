# Summary: cmake-presets

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Presets file reading | 1 | 7m 36s | 1m 55s | 4m 27s | 1m 14s |
| T2 | Condition form and dialog | 1 | 49m 21s | 42m 25s | 2m 28s | 4m 28s |
| T3 | Preset inheritance | 2 | 1h 17m | 53m 55s | 6m 08s | 17m 16s |
| T4 | Field edits, new preset and version | 4 | 1h 51m | 1h 10m | 13m 45s | 27m 22s |
| T5 | Rename and delete with references | 3 | 2h 12m | 1h 40m | 7m 05s | 25m 12s |
| T6 | Preset run commands | 3 | 1h 43m | 1h 07m | 13m 11s | 22m 14s |
| T7 | Presets loading with includes | 2 | 1h 21m | 49m 02s | 6m 07s | 26m 03s |
| T8 | Presets list model | 1 | 53m 41s | 42m 17s | 2m 27s | 8m 57s |
| T9 | Macro expansion | 2 | 1h 09m | 51m 53s | 8m 57s | 8m 17s |
| T10 | Preset details model | 2 | 43m 30s | 30m 24s | 2m 50s | 10m 16s |
| T11 | Preset edit commands | 2 | 39m 38s | 29m 46s | 3m 25s | 6m 27s |
| T12 | Configure with a preset | 1 | 20m 39s | 11m 14s | 1m 33s | 7m 52s |
| T13 | Presets, details and output panels | 1 | 14m 29s | 8m 51s | 46s | 4m 52s |
| T14 | Main window: use presets | 2 | 20m 00s | 10m 12s | 1m 40s | 8m 08s |

Total time: 3h 38m, from the first start to the last done.

Note: some returns to the developer have no review or user comment: they were merge conflicts in shared CMakeLists.txt files, reported by the tool at the move to done (T3 1 time, T4 1 time, T5 1 time, T6 2 times, T9 1 time).

## Why the reviewer rejected
None: the reviewer approved every task at its first review.

## Why the user rejected
- A new preset was written without what CMake requires: T4 (2 times). The real tester saw add_preset write a workflow preset with no steps, build/test/package presets with no configurePreset (also when the only configure preset is hidden), and a configure preset into a version 1 file that stays version 1, all rejected by cmake --list-presets=all; the spec expects valid presets (A1: ci with its configure step) and a refusal with a message when no usable configure preset exists (B5).
- A delete broke the presets that referenced the deleted one: T5 (1 time). The real tester saw delete_preset of a configure preset remove configurePreset from build/test presets and the configure step of the workflow, so cmake rejects the file; the spec expects the presets to stay usable after a confirmed delete (B8, A1).
- An edit did not keep the formatting of the file: T4 (1 time). The real tester saw a change of one binaryDir give a 67-line diff because compact arrays and objects were expanded; the spec expects only the changed field to change (B4).
- An error message named the wrong file or action: T7 (1 time), T14 (1 time). The real tester saw a broken included file reported as "CMakePresets.json is not valid JSON", and a failed reconfigure box whose text said "Cannot open the project"; the spec expects the message to name the file that failed (B15, A1) and the action that failed (B18).
- A cell edit wrote a value the user did not mean: T10 (1 time). The real tester saw list entries such as configurations and targets kept with their spaces (" Debug"), and an unchanged inherits value still rewrite the file; the spec expects trimmed entries and no write when the value does not change (B11).
- Undo did not restore the state before: T11 (1 time). The real tester saw add then undo in a folder with no presets file leave an empty CMakePresets.json that cmake rejects; the spec expects undo to restore the state before, with no file (B14).
- The details panel was hidden behind the list: T14 (1 time). The real tester saw the Preset details dock as a tab behind Presets, so selecting a preset showed nothing; the spec expects the details visible together with the list.
