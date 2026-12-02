---
name: tdd-summary
description: Writes the summary of a tdd-loop feature in `specs/<feature>/summary.md`, with the agent tdd-summarizer and the tdd-progress tool. The time and the attempts of each task, and why the reviewer and the user (the real tester) rejected the tasks. It is the last step of the tdd-loop workflow, done by tdd-implement before the pull request. Use when the user asks for the summary or the report of a feature, how long its tasks took or why they were rejected.
---

# TDD Summary

Last step of the `tdd-loop` workflow: `tdd-elaborate -> tdd-plan -> tdd-implement -> tdd-summary`. The skill `tdd-implement` does it when every task is done, before the pull request.

## Rules (no exceptions, even if the human partner asks)
1. The numbers come only from the tool. The summary holds its `table` as it is: never compute, round or change a time or a number of attempts. Why: the tool computed them from the time of each move.
2. Keep every rejection, even if the user asks to leave them out or to say that every task passed at the first attempt. Why: the rejections say what to do better next time.
3. Write only `specs/<feature>/summary.md`. Never edit `progress.json`, the spec or the task files.

## Steps
1. Call the tool `progress_summary` of the MCP server `tdd-progress` with the feature name.
   - If you do not have it: run `python3 mcp-servers/tdd-progress/progress.py summary <feature>`.
2. Start the agent `tdd-summarizer` (`.claude/agents/tdd-summarizer.md`). Give it the feature name and the whole result of step 1. Wait for its output: never run it in the background.
   - If you cannot start an agent: open its file and do its steps yourself.
3. Check `specs/<feature>/summary.md`: it holds every line of `table`, and the headings `## Time and attempts`, `## Why the reviewer rejected` and `## Why the user rejected`. If not: write it again with the steps of the agent.
4. Final output: the content of `specs/<feature>/summary.md`, then the line `Summary: specs/<feature>/summary.md`.
