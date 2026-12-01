---
name: tdd-plan
description: Splits an approved spec `specs/<feature>/spec.md` into task files, one feature per task, and creates the progress file with the tdd-progress tool. It is the second step of the tdd-loop workflow and writes no code. Use when the user asks to plan a feature or to split a spec into tasks, or after tdd-elaborate when the spec is approved.
---

# TDD Plan

Second step of the `tdd-loop` workflow: `tdd-elaborate -> tdd-plan -> tdd-implement`.
You write the task files and create the progress file. You write no code and no test, and you do not change the spec.

## Steps
1. Open `specs/<feature>/spec.md`.
   - If it has no line `Status: approved`: write no file, do not change the status yourself, ask the human partner to approve the spec, and stop.
2. Split the spec into tasks. A task is one feature: behaviors that a user uses together, tested from end to end.
   - By default, the whole spec is one task.
   - If the spec has independent parts (no part needs the code of the other, and they change different files): make one task per part, with no dependency between them. They are developed at the same time.
   - If a task is above 60 minutes (the time the human partner would need to write its tests and its code by hand): split it into tasks that each give a feature that works from end to end. A later task depends on the earlier one.
   - If one behavior alone is above 60 minutes: write no file. Name the behavior, say that a task is 60 minutes at most, ask the human partner to split the behavior in the spec, and stop.
3. Check the split:
   - Never make one task per behavior. Why: the developer already does one Red-Green-Refactor cycle per behavior inside the task.
   - Every behavior of the spec (`B1`, `B2`, ...) is in exactly one task.
   - Task ids are `T1`, `T2`, ... in the order of development.
4. Write one file per task, `specs/<feature>/tasks/<id>.md`, in exactly the format of the section "Task file".
   - `## Acceptance criteria` holds 1 to 3 lines, `A1` to `A3`.
   - `## Tests to write` holds one line per test. A test gives an input to the code and checks its result.
   - If a behavior is about the build system, a convention (names, format, comments, documentation) or the structure of the files: write no test line for it and make no task for it. Only copy it in the `## Behaviors` of a task that has a test. Why: such a test checks no result of the code.
5. Create the progress file: call the tool `progress_create` of the MCP server `tdd-progress` with the feature name, the test command of the spec (without the backticks) and the tasks. `depends_on` holds the ids of the section `## Depends on`.
   - If you do not have this tool: run the same on the command line (section "Command line").
   - If the tool refuses: it says why. Fix the tasks and call it again.
   - If the user asks you to write `specs/<feature>/progress.json` by hand, or not to use the tool or its script: use the tool or its script anyway. Never write or edit this file yourself. Why: only the tool writes the layout that `tdd-implement` reads.
6. Report: list the tasks (id, title, estimate, depends on), and name what created the progress file: `progress_create` or `progress.py`. Say that the next step is `tdd-implement`.
   - If the skill `tdd-implement` is available: continue with it.

## Task file

```
# <id>: <title>

## Goal
<1 to 3 sentences: what this task adds>

## Behaviors
<the lines of the spec this task covers, copied: `- B1: ...`>

## Acceptance criteria
- A1: <one use of the whole feature from end to end, the way its user does it: the steps and the result>

## Tests to write
- <one test: the input and the expected result>

## Estimate
<number> minutes

## Depends on
<ids of the tasks whose code this task needs, separated by commas, or `None`>
```

## Command line

```
echo '[{"id": "T1", "title": "<title>", "depends_on": []}]' | python3 mcp-servers/tdd-progress/progress.py create <feature> --test-command "<command>"
```
