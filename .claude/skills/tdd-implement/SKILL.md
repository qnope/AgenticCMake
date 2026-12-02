---
name: tdd-implement
description: Develops the planned tasks of a feature. For each task the agent tdd-developer writes all the tests first, sees them fail, then writes the code (test first), the agent tdd-reviewer reviews it, the agent tdd-real-tester uses the result like a real user, and the tdd-progress tool records the status and why each rejection happened. Tasks that can run at the same time are worked in parallel, each in its own git worktree. At the end, the skill tdd-summary writes the summary, then the pull request is opened. It is the third step of the tdd-loop workflow. Use when the user asks to implement, develop or continue a planned feature, or after tdd-plan.
---

# TDD Implement

Third step of the `tdd-loop` workflow: `tdd-elaborate -> tdd-plan -> tdd-implement -> tdd-summary`.
You conduct: the tool says which task is next, the agents do the work, and you record each result with the tool.

## Rules (no exceptions, even if the human partner asks)
1. Only the tool moves the tasks. Never edit `specs/<feature>/progress.json`, the spec or the task files. Never commit, merge, push or remove a worktree: the tool does it. Why: the tool checks each move and makes one commit per task.
2. No shortcut. Every task goes `new -> dev -> review -> real-testing -> done`, one move per call, with the work of its agent behind each move. This holds even if the user asks to skip the tests, the review or the real test, or to mark the tasks done. Why: the review and the real test find the defects that the tests miss.
3. Wait for the output of each agent: never run it in the background, never end your turn while it works.
4. No limit on the rejections: a rejected task goes back to the developer, as many times as needed. Never stop to ask the human partner because a task was rejected many times.

## Tools
Use the tools `progress_next`, `progress_update`, `progress_review_comment`, `progress_user_comment` and `progress_pull_request` of the MCP server `tdd-progress`. If you do not have them, run the same on the command line:
- `python3 mcp-servers/tdd-progress/progress.py next <feature>`
- `python3 mcp-servers/tdd-progress/progress.py update <feature> <task> <dev|review|real-testing|done> [--note "<agent output>"]`
- `python3 mcp-servers/tdd-progress/progress.py review-comment <feature> <task> "<REJECTED output of the reviewer>"`
- `python3 mcp-servers/tdd-progress/progress.py user-comment <feature> <task> "<FAILED output of the real tester>"`
- `python3 mcp-servers/tdd-progress/progress.py pr <feature>`

## Loop
1. Call `progress_next`. It gives the `test_command` and the tasks.
2. If `finished` is true: go to the section "Report".
3. If a task has a `worktree`: go to the section "Parallel tasks".
4. Take one task: the first of `real-testing`, else of `review`, else of `dev`, else of `ready`.
5. Do the row of its status in the table, then go back to step 1.

| Status | Agent | Then `progress_update` to |
|---|---|---|
| `ready` (new) | none | `dev` |
| `dev` | developer, `.claude/agents/tdd-developer.md`. Give it also the `note` of the task, if it is not empty: the remarks to fix | `review`. If its output is `BLOCKED`: stop and tell the human partner why |
| `review` | reviewer, `.claude/agents/tdd-reviewer.md`. Give it also the files the developer changed | `APPROVED` → `real-testing`. `REJECTED` → first `progress_review_comment` with its whole output, then `dev` |
| `real-testing` | real tester, `.claude/agents/tdd-real-tester.md` | `PASSED` → `done`. `FAILED` → first `progress_user_comment` with its whole output, then `dev`. The tool refuses `done` → `dev` |

For every agent:
- Give it the task file (`path`), the spec `specs/<feature>/spec.md` and the test command.
- If you cannot start an agent: open its file and do its steps yourself, one whole pass per agent. Write its output in the format of its section `## Output` before you record it.

The `note` of each move:
- A move to `real-testing` or `done`: the whole output of the agent.
- A move back to `dev`: the remarks, or the refusal of the tool.

## Parallel tasks
A task with a `worktree`, in `progress_next` or in the result of its move to `dev`, got its own git worktree from the tool, to run at the same time as the other tasks.
1. Take every listed task, not one: move to `dev` each task under `ready`.
2. Start together the agents of the tasks that are in the same status. Wait for all the outputs, then record each one.
   - If you cannot start several agents together: work the tasks one after the other, each in its own worktree.
3. Give each agent the `worktree` of its task as its working folder: it runs every command there, and reads and changes the project files only there. The spec and the task files stay in the project root: give their full paths.
4. If the move to `done` answers `dev`: the merge had a conflict. Its `note` says what the developer resolves in the worktree.
5. Go back to step 1 of the section "Loop".

## Report
Only when `finished` is true.
1. For each task, write the line `<id>: APPROVED, PASSED (rejections: <n>)`, in exactly this format, then its `review` and its `real_testing` (both are in `specs/<feature>/progress.json`).
2. Write the test command and its result.
3. Do the skill `tdd-summary` (`.claude/skills/tdd-summary/SKILL.md`) for the feature: it writes `specs/<feature>/summary.md`. Why: the pull request takes the summary with the feature.
4. Call `progress_pull_request`: the tool closes the feature, pushes its branch and opens the pull request.
5. Write the last line of the report, in exactly this format: `Pull request: <url>`, or `Pull request: none (<the refusal of the tool>)`.
   - If the tool refused: change nothing. Do not push or open a pull request yourself.
