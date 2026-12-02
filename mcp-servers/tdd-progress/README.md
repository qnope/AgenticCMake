# tdd-progress

Deterministic progress tracking for the `tdd-loop` workflow. It decides, with no judgment, which task can start and whether a feature is finished.

| File | Role |
|---|---|
| `progress.py` | The rules and a command line. Standard library only. |
| `server.py` | MCP server (stdio) that exposes the same operations. Needs the packages of `requirements.txt`: the install script puts them in `.venv`. |
| `web.py`, `web.html` | The web view: a page that shows, live, which agent works on which task. Standard library only. |
| `test_progress.py`, `test_server.py`, `test_web.py` | Unit tests: `python3 -m unittest discover -s mcp-servers/tdd-progress`. |

## Data

One feature is one folder in the project that uses the workflow:

```
specs/<feature>/
├── spec.md
├── progress.json
├── summary.md     the summary of the feature: time and attempts per task, why the tasks were rejected
├── tasks/
│   ├── T1.md
│   └── T2.md
└── real-testing/
    └── T1/        what the real tester used and saw for the task T1 (programs, outputs, screenshots)
```

```json
{
  "feature": "login",
  "status": "open",
  "created": "2026-12-01T09:50:00Z",
  "test_command": "cmake --build build && ctest --test-dir build",
  "tasks": [
    {"id": "T1", "title": "Reject an empty password", "file": "tasks/T1.md",
     "depends_on": [], "status": "done", "rejections": 1,
     "note": "REJECTED\n- tests/test_login.py: no test for B1 -> add a test with an empty password",
     "history": [{"status": "dev", "time": "2026-12-01T10:00:00Z"}, {"status": "review", "time": "2026-12-01T10:10:00Z"},
                 {"status": "dev", "time": "2026-12-01T10:12:00Z"}, {"status": "review", "time": "2026-12-01T10:20:00Z"},
                 {"status": "real-testing", "time": "2026-12-01T10:25:00Z"}, {"status": "done", "time": "2026-12-01T10:30:00Z"}],
     "review": "APPROVED\n- test_rejects_empty_password",
     "real_testing": "PASSED\n- B1: ran the program with an empty password -> it printed 'password required'"},
    {"id": "T2", "title": "Lock after 3 failures", "file": "tasks/T2.md",
     "depends_on": ["T1"], "status": "new", "rejections": 0, "note": ""}
  ],
  "review_comments": [
    {"task": "T1", "time": "2026-12-01T10:11:00Z",
     "comment": "REJECTED\n- tests/test_login.py: no test for B1 -> add a test with an empty password"}
  ],
  "user_comments": []
}
```

## Rules

- A task goes `new -> dev -> review -> real-testing -> done`. A review or a real test can send it back: `review -> dev`, `real-testing -> dev`. Any other move is refused.
- `new -> dev` is refused while a task of `depends_on` is not `done`.
- `review -> real-testing` needs the reviewer output as note: its first line is `APPROVED`. It is kept in the field `review` of the task.
- `real-testing -> done` needs the real tester output as note: its first line is `PASSED`. It is kept in the field `real_testing` of the task. The move then runs `test_command` from the project root. It is refused while the command fails.
- `review -> dev` and `real-testing -> dev` need a note (the remarks). It is kept in the field `note` of the task and adds 1 to `rejections`. There is no limit: a task can be rejected any number of times.
- `create` keeps its time (UTC, to the second) in the field `created` of the feature.
- Each move adds its status and its time (UTC, to the second) to the field `history` of the task. A refused move adds nothing.
- Why a task was rejected is kept in two lists of the file. `review_comments`: what the reviewer said when it rejected a task. `user_comments`: what the user said when it rejected a task; the user is the real tester, which uses the product as a real user. Each entry has the task, the time and the comment. The workflow adds an entry at each rejection, with `progress_review_comment` or `progress_user_comment`. A comment is refused when it is empty, when it is not a rejection (the first line of a review comment is `REJECTED`, the first line of a user comment is `FAILED`), when the task is unknown and when the feature is closed.
- `create` refuses a duplicate id, an unknown dependency, a dependency cycle, and a feature that has already started.
- `verify` looks at every feature that is `open` and has at least one task out of `new`. It fails while a task is not `done` or the test command fails. When both checks pass, the feature becomes `closed`.

## Git

These rules apply when the project root is the top folder of a git repository and is on a branch. In any other project, the tool runs no git command and the rules above do not change.

- **One branch per feature.** `new -> dev` on the default branch creates the branch `feature/<feature>` and switches to it. The default branch is the one that `origin/HEAD` names, else `main` or `master`. On any other branch, the tool stays on it. The move is refused when the branch cannot be created.
- **One commit per task.** `real-testing -> done` commits every change of the project, except the build folders, with the message `<feature> <task id>: <title>` (example: `login T1: Reject an empty password`). The result has `commit`: the short hash. The move is refused while the commit fails (a pre-commit hook that fails, for example): the task stays `real-testing`.
- **No build folder in a commit.** Before a task starts and before each commit, the tool makes git ignore the build folders. A build folder is a folder named `build`, `cmake-build-*`, `out`, `dist`, `target`, `node_modules`, `__pycache__`, `.venv` or `venv`, at any depth, or a folder that holds a file `CMakeCache.txt`, whatever its name. The tool writes them in `.git/info/exclude`: git ignores them in this clone only, and no file of the project changes. What `.gitignore` names is not committed either. Two limits:
  - A folder that holds a tracked file is never ignored. So a build folder that is already committed stays in git: remove it with `git rm -r --cached <folder>`, then commit.
  - A new folder with one of these names is not committed. To commit it, run `git add -f <folder>` once: it then holds a tracked file.
- **One commit for the end.** When a feature becomes `closed`, the tool commits the folder `specs/<feature>/` alone (`progress.json` and `summary.md`), with the message `<feature>: closed`.
- **One pull request per feature.** `pr` closes the feature as `verify` does, pushes its branch to `origin`, then opens the pull request with the GitHub command line: `gh pr create`. The title is the feature name. The body lists the tasks and the test command. It is refused when a task is not `done`, the test command fails, the branch is the default branch of `origin`, the push fails or `gh` fails. When only `gh` fails, the branch is pushed: open the pull request by hand.

## Parallel tasks

Tasks that can run at the same time are each developed in their own git worktree, then merged in the project root. The rules of `## Git` still apply: the worktrees start from the branch of the feature, and each task is one commit on it.

- `new -> dev` gives the task a worktree when another task is ready or in progress. The worktree is the folder `.worktrees/<feature>/<task id>`, on the branch `tdd/<feature>/<task id>`, created from the last commit of the project root. This commit holds the work of every task of `depends_on`: they are all `done`, so each one is already merged or committed there. The field `worktree` of the task keeps its path. A task that has no other task to run with is developed in the project root.
- A worktree needs three things: the project root is the top folder of a git repository and is on a branch, the repository has a commit, and no change is uncommitted outside `specs/`. When one is missing, the task is developed in the project root, and the result of the move has `no_worktree`: the reason. Exception: while another task has a worktree, the move is refused with the reason and the task stays `new`, because it cannot share the project root with the tasks that run in their worktree.
- `real-testing -> done` for a task with a worktree does these steps in order. When a step fails, the move is refused and the task stays in `real-testing` with its worktree. A merge conflict in step 2 is the exception:
  1. It moves the folder `specs/<feature>/real-testing/<task id>/` of the worktree, if the real tester wrote it there, to the project root. Then it commits what is not committed in the worktree, except `specs/` and the build folders.
  2. It merges the last commit of the project root into the worktree. On a conflict, it cancels the merge and sends the task back to `dev` itself, as a rejection: the result of the move has the status `dev`, `note` names the files in conflict and the `git merge` command to run in the worktree, and `rejections` gets 1 more. The developer resolves the conflict in the worktree, then the task is reviewed and really tested again.
  3. It runs `test_command` in the worktree.
  4. It adds one commit `<feature> <task id>: <title>` to the branch of the project root. This commit holds the content of the worktree. Before this step, the project root does not change.
  5. It runs `test_command` in the project root, as for every task.
  6. It puts the other changes of the project root (`progress.json`, what the real tester kept) in the commit of step 4: the task is one commit. The result has `commit`: its short hash.

  Then it removes the worktree, its branch and the field `worktree`.
- `.worktrees/` is added to `.git/info/exclude`: git does not show it in the project root.
- Two `update` calls on one feature at the same time run one after the other. Not on Windows: there, call `update` one at a time.
- The tool refuses to run from inside a worktree: it runs from the project root.

Limits:

- A worktree holds only the files that git tracks. A build folder or installed dependencies are not in it: set them up in the worktree if the test command needs them.
- A test runner that also searches the hidden folders finds the tests of `.worktrees/`: exclude this folder in its configuration.

## MCP tools

| Tool | Does |
|---|---|
| `progress_create(feature, test_command, tasks)` | Creates `progress.json`, every task `new`. |
| `progress_next(feature)` | Lists the `ready` tasks (new, all dependencies done), the tasks in `dev`, `review` and `real-testing`, the `waiting` ones, `finished` and the `test_command`. |
| `progress_update(feature, task_id, status, note)` | Moves one task to its next status. `note` is the output of the reviewer or of the real tester: required for `real-testing`, for `done` and for a rejection. Creates and merges the worktree of a parallel task. |
| `progress_review_comment(feature, task_id, comment)` | Adds why the reviewer rejected the task to `review_comments`. |
| `progress_user_comment(feature, task_id, comment)` | Adds why the user (the real tester) rejected the task to `user_comments`. |
| `progress_summary(feature)` | Gives, for each task, its attempts, its time and its comments, and the same as a table (see `## Summary`). |
| `progress_pull_request(feature)` | Closes a finished feature, pushes its branch and opens its pull request. The result has `branch` and `url`. |
| `progress_status(feature)` | Gives the summary and the dashboard (see below) of one feature. With no name: of every feature. |

Register the server in your tool with this command, started from the project root:

```
python3 mcp-servers/tdd-progress/server.py
```

Example for a tool that reads an `mcpServers` JSON config:

```json
{"mcpServers": {"tdd-progress": {"command": "python3", "args": ["mcp-servers/tdd-progress/server.py"]}}}
```

The project root is the folder the server starts in. Set `TDD_PROGRESS_ROOT` to use another one.

## Command line

Same operations, same rules, no dependency. The stop hook `hooks/tdd_gate.py` runs `verify`: register it in your tool as a hook that runs when the agent stops. The file `README.md` at the root of this repository says when this hook blocks the stop.

```
python3 mcp-servers/tdd-progress/progress.py create <feature> --test-command "<command>" --tasks tasks.json
python3 mcp-servers/tdd-progress/progress.py next <feature>
python3 mcp-servers/tdd-progress/progress.py update <feature> <task> <dev|review|real-testing|done> [--note "<agent output>"]
python3 mcp-servers/tdd-progress/progress.py review-comment <feature> <task> "<REJECTED output of the reviewer>"
python3 mcp-servers/tdd-progress/progress.py user-comment <feature> <task> "<FAILED output of the real tester>"
python3 mcp-servers/tdd-progress/progress.py summary <feature>
python3 mcp-servers/tdd-progress/progress.py status [<feature>] [--json]
python3 mcp-servers/tdd-progress/progress.py verify
python3 mcp-servers/tdd-progress/progress.py pr <feature>
```

`tasks.json` is a list: `[{"id": "T1", "title": "...", "depends_on": []}]`. Every command prints JSON and exits `0`, except `status`: it prints the dashboard, and the summary as JSON with `--json`. A refusal prints `ERROR: <reason>` on standard error and exits `1`. `verify` prints `{}` and exits `0`, or prints one `FAIL:` line per problem and exits `1`.

## Dashboard

`status` shows every feature and its tasks. Give a feature name to show only that feature.

```
$ python3 mcp-servers/tdd-progress/progress.py status
login (open): 1 of 3 tasks done
  TASK  STATUS  REJECTIONS  TITLE
  T1    done    0           Reject an empty password
  T2    dev     3           Hash the password
  T3    new     0           Lock after 3 failures

signup (closed): 1 of 1 tasks done
  TASK  STATUS  REJECTIONS  TITLE
  T1    done    0           Send the welcome mail
```

- The first line of a block is the feature, `open` or `closed`, and its number of tasks that are `done`.
- `REJECTIONS` is the number of times the task was sent back to `dev`, by the review or by the real test.
- With no feature in `specs/`, the command prints `No feature: specs/ holds no progress.json.`

The summary is the same data for a program: `status --json` prints it, and `progress_status` returns it with the dashboard under the key `dashboard`.

```json
{"feature": "login", "status": "open",
 "counts": {"new": 1, "dev": 1, "review": 0, "real-testing": 0, "done": 1},
 "tasks": {"T1": "done", "T2": "dev", "T3": "new"},
 "rejections": {"T1": 0, "T2": 3, "T3": 0},
 "remaining": ["T2", "T3"], "finished": false}
```

## Summary

`summary` (the MCP tool `progress_summary`) gives the numbers of a feature. The skill `tdd-summary` puts them in `specs/<feature>/summary.md` with the reasons of the rejections.

- `attempts`: the runs of the developer on the task: 1, plus 1 for each rejection. A task that is `new` has 0.
- `seconds`: from the first move to `dev` to the move to `done`. `seconds_by_status`: the time of the task in `dev`, `review` and `real-testing`. Both come from `history`. They are `null` while the task is not done, or when its history misses a move to `dev` (a task started before the tool kept the times).
- `review_comments`, `user_comments`: the comments of the task, oldest first.
- `seconds` of the feature: from the first move of a task to the last one, `null` while a task has no time. With tasks at the same time, it is less than the sum of the tasks.
- `table`: the same numbers as a Markdown table, `unknown` for `null`.

```
| Task | Title | Attempts | Time | Developer | Reviewer | Real tester |
|---|---|---|---|---|---|---|
| T1 | Reject an empty password | 2 | 30m 00s | 18m 00s | 7m 00s | 5m 00s |
| T2 | Lock after 3 failures | 1 | 12m 00s | 8m 00s | 2m 00s | 2m 00s |

Total time: 42m 00s, from the first start to the last done.
```

## Web view

`web.py` serves a page that shows the progress live, in the browser. Start it from the project root, in a second terminal, while the workflow works:

```
$ python3 mcp-servers/tdd-progress/web.py --open
TDD progress of /home/me/my-project: http://127.0.0.1:8765/ (Ctrl+C stops it)
```

The page shows, from top to bottom:

- **At work now.** One card per agent that works on a task: `tdd-developer` for a task in `dev`, `tdd-reviewer` for a task in `review`, `tdd-real-tester` for a task in `real-testing`. The card gives the feature, the task, its rejections, its worktree and the time since the task got this status.
- **One block per feature.** The newest feature comes first: the features are in the order of their creation, newest first. A block gives its status, when it was created, when it last changed, the number of tasks done, the test command, and one column per step: `To do` (`new`), `Developer`, `Reviewer`, `Real tester`, `Done`. A task is a card in the column of its status. A card moves to the next column when the task changes status. A card in `To do` says which tasks it waits for. A card can show the remarks to fix, the review and the real test.
- **Summary.** Under the columns of a feature, the file `specs/<feature>/summary.md` that the skill `tdd-summary` wrote at the end of the feature: the time and the attempts of each task, and why the tasks were rejected. Its tables, headings and lists are drawn. The block is shown only when the file exists. A click on the title `Summary` folds or unfolds it. The button `Summary` next to the name of the feature opens the feature and shows its summary: a closed feature is folded.
- **Why tasks were rejected.** Under the summary of a feature, one block per task that was rejected at least once. The block lists the comments of this task in `review_comments` and `user_comments`, oldest first. Each comment shows who rejected the task (`Reviewer` or `Real tester`), the attempt it rejected (`rejected attempt 2`), its time and its whole text. When the task has more rejections than comments (a merge conflict, or a rejection made before the comments were kept), the block says how many have no comment. A click on the title `Why tasks were rejected` folds or unfolds the list. The button `Reasoning` of a block opens the panel of its task.
- **What changed.** Each status change, newest first, with its time.
- **The reasoning of the agents.** A click on a card of a task, or on its button `Reasoning`, opens a panel on the right side. The panel has one tab per run of an agent on this task, oldest first: for example `Developer 1`, `Reviewer 2`, `Developer 3`. A tab shows, in order and with the time of each step: the prompt that the main agent gave, each message of the agent, its reasoning, and each tool call (a command, a file read or changed) with its input and its output. A failed tool call is marked. The tab of an agent that works now shows its new steps every second. `Escape` or the button `×` closes the panel.
- **The summary of each agent.** At the top of the tab of a finished run, the block `Summary` gives the last message of the agent: the output it gave back to the main agent. For example `Task`, `RED`, `GREEN`, `REFACTOR` and `Files` for the developer, `APPROVED` or `REJECTED` and the remarks for the reviewer, `PASSED` or `FAILED` for the real tester. While the agent works, the block says that the summary comes when it has finished.

Rules:

- The page reads `/api/progress` every second. Each answer reads `specs/*/progress.json` and `specs/*/summary.md` again: the page is never older than one second. The program changes no file.
- The agent of a task comes from its status. The tool does not know if the agent really runs: a task in `review` shows `tdd-reviewer` until its status changes, even if the session stopped.
- The time of a status and the list `What changed` start when `web.py` starts: a change made before has no time and is not in the list. The time of a change is the time of the last write of its `progress.json`.
- The attempt of a comment comes from the `history` of its task: it is the number of moves to `review` made before the time of the comment. Each attempt of the developer goes to the reviewer once, so the first attempt is 1. A task with no move to `review` in its `history` gives no attempt: the comment shows `rejected an attempt`.
- The time of creation of a feature is its field `created`. A `progress.json` written before this field has none: the time is then the first move of its tasks in `history`, else the time of the last write of the file. Two features created at the same second are in the order of their names.
- A `progress.json` that cannot be read is shown as `not readable`, with the reason. The other features are still shown.
- When the server stops, the page says so and shows the last data it has. Start `web.py` again: the page goes on alone.

Rules of the reasoning:

- The panel reads the transcripts that Claude Code writes for each subagent: `~/.claude/projects/<project>/<session>/subagents/agent-<id>.jsonl`, and its metadata `agent-<id>.meta.json`. `<project>` is the path of the project root, each character that is not a letter or a digit replaced by `-`. When `CLAUDE_CONFIG_DIR` is set, the folder is `$CLAUDE_CONFIG_DIR/projects/` instead of `~/.claude/projects/`. Start `web.py` with the same `CLAUDE_CONFIG_DIR` as Claude Code.
- A transcript is a run of a task when its agent is `tdd-developer`, `tdd-reviewer` or `tdd-real-tester`, and the prompt of the agent names the task file `specs/<feature>/tasks/<task id>.md`. The skill `tdd-implement` gives this path to each agent. The run of an agent that got no task path is not shown.
- A run is `finished` when the metadata of Claude Code says so. Until then, its tab shows a dot that pulses.
- The summary of a run is its last message, when no tool call comes after it. A run that is not finished, or that ends on a tool call, has no summary.
- The reasoning is the text that Claude Code keeps. When the model gives no text of its reasoning (`thinkingDisplay: omitted` in the transcript), the panel shows only that the agent thought, and for how long. The messages and the tool calls of the agent are always shown.
- A message is cut after 20,000 characters, a tool input or output after 6,000 characters.
- `/api/transcript/<agent id>` gives only a run of this project. Any other id gets `404`.
- The format of these files is not a public interface of Claude Code. It was read from Claude Code 2.1.333. A later version can change it: the panel then shows no run.

Rules of the reasoning with Cursor:

- The panel also reads the transcripts that Cursor writes for each subagent: `~/.cursor/projects/<project>/agent-transcripts/<conversation>/subagents/<id>.jsonl`. The transcript of the main agent is `<conversation>/<conversation>.jsonl`. `<project>` is the path of the project root, each `/` and `.` replaced by `-`, a run of `-` made one `-`, and the `-` at both ends removed. A folder of `~/.cursor/projects/` whose file `.workspace-trusted` names the project root is read too. When `CURSOR_CONFIG_DIR` is set, the folder is `$CURSOR_CONFIG_DIR/projects/` instead of `~/.cursor/projects/`.
- A Cursor transcript does not name its agent. The agent comes from the call of the main agent that started it: the call whose prompt is in the first message of the subagent. A run whose call is not found is shown as `Agent`. A run of another agent than the three of the workflow is not shown.
- A Cursor transcript keeps no output of the tool calls and no time. The panel shows the input of each tool call, no output and no time of each step. The tabs of a task follow the time of the last change of each transcript, oldest first. A run is `finished` when the last line of its transcript ends a turn.
- The format of these files is not a public interface of Cursor. It was read from descriptions written by users of Cursor, not from Cursor itself, and it was not tried in Cursor. A version of Cursor that writes another format shows no run.

Options:

| Option | Does |
|---|---|
| `--root <folder>` | The project root. Default: the current folder. |
| `--port <number>` | Default: `8765`. `0` takes a free port. A port that is taken is refused: `ERROR: cannot listen on ...`, exit code `1`. |
| `--host <address>` | Default: `127.0.0.1`: only this machine sees the page. Another address, such as `0.0.0.0`, shows the page, the remarks and the paths of the project to every machine that can reach this one. |
| `--open` | Opens the page in the browser. |

## Install the workflow in a project

Run these commands from the root of your project. `A` is the path of this repository. Use `install_cursor.py` for Cursor.

```
A=/path/to/Agentic
$A/install_claude.py workflow/tdd-loop workflow/tdd-bugfix
```

`workflow/tdd-loop` is the way of a feature, `workflow/tdd-bugfix` is the short way of a bug: install one or both. The script copies their skills, the three agents, the stop hook and this server into the project, and registers the server and the hook in the config files of the tool. It also creates the Python environment `mcp-servers/tdd-progress/.venv`, installs `requirements.txt` in it, and makes the tool start the server with it. The file `README.md` at the root of this repository gives the details.

Start the tool in the project. Accept the MCP server `tdd-progress` and the hook when it asks. Then:

1. Write `/tdd-elaborate <what the feature does, and the command that runs the tests>`. Answer the questions, if any.
2. Read `specs/<feature>/spec.md` and say that you approve it. The plan and the development follow with no other pause.
3. To continue a feature in a later session, write `Continue the feature <feature>`.
4. To see where every feature is, write `Show the progress`, or run `python3 mcp-servers/tdd-progress/progress.py status` in a terminal. To follow it live in the browser, run `python3 mcp-servers/tdd-progress/web.py --open` (see `## Web view`).
5. To fix a bug, write `/tdd-bugfix <the input, the result you get, the result you expect>`. A test that fails proves the bug first. Then the fix is developed, reviewed and really tested as the one task of the feature `fix-<name>`, with no spec to approve and no plan.
6. In a git repository, nothing more to do: the feature gets its branch `feature/<feature>`, each done task is one commit, and the pull request is opened at the end (see `## Git`). The pull request needs the GitHub command line `gh`, signed in.
