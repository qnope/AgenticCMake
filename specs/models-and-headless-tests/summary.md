# Summary: models-and-headless-tests

## Time and attempts
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Table and tree model templates | 2 | 6m 46s | 3m 15s | 2m 02s | 1m 29s |
| T2 | Variables model on the table template | 1 | 4m 56s | 2m 06s | 43s | 2m 07s |
| T3 | Project tree model on the tree template | 2 | 22m 02s | 18m 16s | 1m 30s | 2m 16s |
| T4 | Headless fast tests and import std | 1 | 8m 32s | 6m 43s | 42s | 1m 07s |

Total time: 37m 28s, from the first start to the last done.

## Why the reviewer rejected
- The test command failed: T1 (1 time). The remarks asked to make the full test run pass, either by tearing down the QApplication of the gui tests before static destruction (crash at exit) or by confirming the failure already existed and having the headless-tests task handle it.
- A tested behavior lost its test when a test was removed: T3 (1 time). The remarks asked to add a test that directory and target nodes get different icons, and to port the test that subdirectories keep the model order.

## Why the user rejected
None: the real tester passed every task at its first real test.
