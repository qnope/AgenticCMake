# Summary: remove-modules

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Core layer without modules | 1 | 7m 05s | 4m 35s | 38s | 1m 52s |
| T2 | GUI layer without modules | 2 | 13m 01s | 5m 02s | 1m 09s | 6m 50s |

Total time: 20m 14s, from the first start to the last done.

## Why the reviewer rejected
- A leftover mention of modules: T2 (1 time). The remark asked to remove "`import std`" from the description of `.github/actions/setup/action.yml`, since no module or `import` may remain.

## Why the user rejected
- None: the real tester passed both tasks at the first real test.
