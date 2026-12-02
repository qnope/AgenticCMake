#!/usr/bin/env python3
"""Web view of the progress of the tdd-loop workflow: which agent works on which task now. Standard library only.

Start it from the project root: `python3 mcp-servers/tdd-progress/web.py`, then open the address it prints.
The page `web.html` asks `/api/progress` every second: the answer is read again from `specs/<feature>/progress.json`
and `specs/<feature>/summary.md`.
`/api/transcript/<agent id>` gives what one agent said, thought and did. Claude Code writes it in its own folder,
`~/.claude/projects/<project>/<session>/subagents/agent-<agent id>.jsonl`, and Cursor in
`~/.cursor/projects/<project>/agent-transcripts/<conversation>/subagents/<agent id>.jsonl`.
This program changes no file.
"""
import argparse
import json
import os
import re
import sys
import threading
import time
import webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

sys.dont_write_bytecode = True  # No __pycache__ in the project.
import progress  # noqa: E402

# The status of a task says which agent holds it.
AGENTS = {"dev": "tdd-developer", "review": "tdd-reviewer", "real-testing": "tdd-real-tester"}
# Who rejected a task, as `progress.comment` names it -> the agent. The user is the real tester.
REJECTED_BY = {"review": "tdd-reviewer", "user": "tdd-real-tester"}
MAX_EVENTS = 100
PAGE = Path(__file__).with_name("web.html")
# The prompt that starts an agent names the file of its task: that names the feature and the task.
TASK_FILE = re.compile(r"specs[/\\]([a-z0-9]+(?:-[a-z0-9]+)*)[/\\]tasks[/\\]([A-Za-z0-9_-]+)\.md")
AGENT_ID = re.compile(r"[A-Za-z0-9_-]+")
QUERY = re.compile(r"\s*<user_query>\s*(.*?)\s*</user_query>\s*", re.DOTALL)  # How Cursor wraps a prompt.
TURN_END = ("turn_ended", "turn_end")  # The type of the last line of a Cursor transcript whose agent has finished.
MAX_TEXT, MAX_OUTPUT = 20000, 6000  # Characters of one message, and of one tool input or output.
# The input of a tool that says best what the call does.
SUMMARY = ("command", "file_path", "notebook_path", "path", "pattern", "url", "query", "description", "prompt")


def _time(text):
    """Turn the time of a transcript line (ISO 8601, in UTC) into seconds. None when there is none."""
    try:
        return datetime.fromisoformat(text.replace("Z", "+00:00")).timestamp()
    except (AttributeError, TypeError, ValueError):
        return None


def _cut(text, limit):
    return text if len(text) <= limit else text[:limit] + f"\n... ({len(text) - limit} more characters)"


def _text(content):
    """The text of a message or of a tool output: a string, or a list of blocks."""
    if isinstance(content, str):
        return content
    if not isinstance(content, list):
        return ""
    return "\n".join(block.get("text", "") if block.get("type") == "text" else f"[{block.get('type')}]"
                     for block in content if isinstance(block, dict))


def _prompt(text):
    """The text of a prompt, without the tags that Cursor puts around it."""
    wrapped = QUERY.fullmatch(text)
    return wrapped[1] if wrapped else text


def _summary(tool_input):
    if isinstance(tool_input, dict):
        for key in SUMMARY:
            if isinstance(tool_input.get(key), str) and tool_input[key].strip():
                return _cut(tool_input[key].strip().splitlines()[0], 200)
    return ""


def _steps(path):
    """Read a transcript. Return what the agent was told, said, thought and did, in order.

    A tool call is one step: its output is added to it when it comes. A line of Claude Code has `type` and `timestamp`;
    a line of Cursor has only `role`: no time, and no output of its tool calls.
    """
    steps, calls = [], {}
    with path.open(encoding="utf-8", errors="replace") as lines:
        for text in lines:
            try:
                entry = json.loads(text)
                if not isinstance(entry, dict) or entry.get("isMeta"):
                    continue
                role = entry.get("type") if entry.get("type") in ("user", "assistant") else entry.get("role")
                if role not in ("user", "assistant"):
                    continue
                at, content = _time(entry.get("timestamp")), entry["message"]["content"]
                if isinstance(content, str):
                    content = [{"type": "text", "text": content}]
                for block in content:
                    kind = block.get("type") if isinstance(block, dict) else None
                    if kind == "text":
                        text = block.get("text", "")
                        steps.append({"kind": "text" if role == "assistant" else "prompt", "time": at,
                                      "text": _cut(text if role == "assistant" else _prompt(text), MAX_TEXT)})
                    elif kind == "thinking":
                        duration = entry.get("thinkingDurationMs")
                        steps.append({"kind": "thinking", "time": at, "text": _cut(block.get("thinking") or "", MAX_TEXT),
                                      "seconds": duration / 1000 if isinstance(duration, (int, float)) else None})
                    elif kind == "tool_use":
                        call = {"kind": "tool", "time": at, "name": str(block.get("name", "")),
                                "summary": _summary(block.get("input")),
                                "input": _cut(json.dumps(block.get("input"), indent=2, ensure_ascii=False), MAX_OUTPUT),
                                "result": None, "error": False}
                        calls[block.get("id")] = call
                        steps.append(call)
                    elif kind == "tool_result" and block.get("tool_use_id") in calls:
                        call = calls[block["tool_use_id"]]
                        call["result"] = _cut(_text(block.get("content")), MAX_OUTPUT)
                        call["error"] = block.get("is_error") is True
            except (ValueError, LookupError, TypeError, AttributeError):
                continue
    return steps


def _claude_folders(root):
    """The folders where Claude Code keeps the sessions started in the project root.

    Claude Code names the folder after the path, each character that is not a letter or a digit replaced by `-`.
    A name longer than 200 characters is cut at 200 and ends with a hash.
    """
    projects = Path(os.environ.get("CLAUDE_CONFIG_DIR") or Path.home() / ".claude") / "projects"
    name = re.sub(r"[^a-zA-Z0-9]", "-", str(root))
    return [projects / name] if len(name) <= 200 else sorted(projects.glob(name[:200] + "-*"))


def _cursor_folders(root):
    """The folders where Cursor keeps the conversations started in the project root.

    Cursor names the folder after the path: each `/` and `.` becomes `-`, a run of `-` becomes one `-`, and the `-` at
    both ends go. A folder whose file `.workspace-trusted` names the project root is one too.
    """
    projects = Path(os.environ.get("CURSOR_CONFIG_DIR") or Path.home() / ".cursor") / "projects"
    name = re.sub(r"-+", "-", re.sub(r"[/.]", "-", str(root))).strip("-")
    found = [projects / name] if (projects / name).is_dir() else []
    for trusted in projects.glob("*/.workspace-trusted"):
        try:
            if Path(json.loads(trusted.read_text())["workspacePath"]).resolve() == root and trusted.parent not in found:
                found.append(trusted.parent)
        except (OSError, ValueError, LookupError, TypeError):
            continue
    return found


def _last_line(path):
    """The last line of a file, read from its end."""
    with path.open("rb") as file:
        file.seek(max(0, file.seek(0, os.SEEK_END) - 4096))
        lines = file.read().decode("utf-8", errors="replace").strip().splitlines()
    return lines[-1] if lines else ""


def _state(data, task):
    """What the page shows for a task: its status, or `waiting` or `ready` for a new task."""
    if task["status"] == "new":
        return "waiting" if progress._unfinished_dependencies(data, task) else "ready"
    return task["status"]


def _comments(data, task):
    """Why a task was rejected, oldest first: the agent that rejected it, the attempt, the time and the comment.

    The attempt is the number of moves to `review` made before the comment: each attempt of the developer goes to the
    reviewer once, and the reviewer or the real tester rejects it before the next attempt. It is None when the history
    of the task has no such move (a task started before the tool kept the times).
    """
    reviews = [_time(entry["time"]) for entry in task.get("history", []) if entry["status"] == "review"]
    found = [{"agent": REJECTED_BY[author], "time": _time(entry["time"]), "comment": entry["comment"]}
             for author, key in progress.COMMENTS.items() for entry in data.get(key, []) if entry["task"] == task["id"]]
    for comment in found:
        at = comment["time"]
        comment["attempt"] = sum(review is not None and at is not None and review <= at for review in reviews) or None
    return sorted(found, key=lambda comment: comment["time"] or 0)


def _created(data, updated):
    """When a feature was created: its field `created`. A file written before this field has the first move of its
    tasks instead, and a file with no move has the time of its last write."""
    times = [_time(entry["time"]) for task in data["tasks"] for entry in task.get("history", [])]
    return _time(data.get("created")) or min(filter(None, times), default=None) or updated


def _summary_file(path):
    """The text of `summary.md` next to a progress file: the summary that the skill tdd-summary wrote. None when
    there is none."""
    try:
        return _cut(path.with_name("summary.md").read_text(encoding="utf-8", errors="replace"), MAX_TEXT)
    except OSError:
        return None


def _feature(root, path):
    """Read one progress file. Return the feature as the page shows it, or with `error` when the file cannot be used.

    `created` is when the feature was created: the page shows the newest feature first. `summary` is its summary file."""
    feature = {"feature": path.parent.name, "updated": None, "created": None, "summary": _summary_file(path)}
    try:
        feature["updated"] = feature["created"] = path.stat().st_mtime
        data = json.loads(path.read_text())
        tasks = []
        for task in data["tasks"]:
            state = _state(data, task)
            tasks.append({
                "id": task["id"], "title": task["title"], "status": task["status"], "state": state,
                "agent": AGENTS.get(state), "rejections": task["rejections"],
                "waiting_for": progress._unfinished_dependencies(data, task) if state == "waiting" else [],
                "note": task.get("note", ""), "review": task.get("review", ""),
                "real_testing": task.get("real_testing", ""), "worktree": task.get("worktree"), "since": None,
                "comments": _comments(data, task),
            })
        return {**feature, "status": data["status"], "test_command": data["test_command"], "tasks": tasks,
                "created": _created(data, feature["updated"])}
    except (OSError, ValueError, LookupError, TypeError, AttributeError, progress.ProgressError) as error:
        reason = f"{type(error).__name__}: {error}"
        return {**feature, "error": f"{path.relative_to(root).as_posix()} cannot be used ({reason})"}


class View:
    """What the page shows. It keeps the status of each task it saw, to say what changed since, and when."""

    def __init__(self, root):
        self.root = Path(root).resolve()
        self.seen = {}    # feature -> {None: status of the feature, task id: status of the task}
        self.since = {}   # (feature, task id) -> time of the last change that was seen
        self.events = []  # The changes that were seen, newest first.
        self.prompts = {}  # transcript -> (feature, task, start) named by its first line, or None: it never changes.
        self.first = {}    # Cursor transcript -> the text of its first line: it never changes.
        self.calls = {}    # Cursor transcript of a main agent -> (its time, the subagents it started: (agent, prompt))
        self.lock = threading.Lock()

    def _run(self, meta):
        """Read the metadata of one agent. Return its run, or None when it is not an agent of the workflow on a task."""
        agent_id = meta.name.removeprefix("agent-").removesuffix(".meta.json")
        try:
            data = json.loads(meta.read_text())
            agent = str(data.get("agentType", "")).rpartition(":")[2]
            if agent not in AGENTS.values() or not AGENT_ID.fullmatch(agent_id):
                return None
            transcript = meta.with_name(f"agent-{agent_id}.jsonl")
            if transcript not in self.prompts:
                with transcript.open(encoding="utf-8", errors="replace") as lines:
                    first = json.loads(lines.readline())
                found = TASK_FILE.search(_text(first["message"]["content"]))
                self.prompts[transcript] = found and (found[1], found[2], _time(first.get("timestamp")))
        except (OSError, ValueError, LookupError, TypeError, AttributeError):
            return None
        if not self.prompts[transcript]:
            return None
        feature, task, started = self.prompts[transcript]
        return {"id": agent_id, "agent": agent, "feature": feature, "task": task, "started": started,
                "finished": data.get("finished") is True, "source": "claude", "transcript": transcript,
                "updated": started}

    def _started(self, path):
        """The subagents that a Cursor main agent started: (agent, prompt), from the tool calls of its transcript."""
        stamp = path.stat().st_mtime_ns
        if self.calls.get(path, (None,))[0] != stamp:
            found = []
            with path.open(encoding="utf-8", errors="replace") as lines:
                for text in lines:
                    if '"subagent_type"' not in text:
                        continue
                    try:
                        for block in json.loads(text)["message"]["content"]:
                            if block.get("type") == "tool_use" and isinstance(block["input"].get("subagent_type"), str):
                                found.append((block["input"]["subagent_type"].rpartition(":")[2],
                                              str(block["input"].get("prompt") or "").strip()))
                    except (ValueError, LookupError, TypeError, AttributeError):
                        continue
            self.calls[path] = (stamp, found)
        return self.calls[path][1]

    def _cursor_run(self, path):
        """Read one Cursor subagent. Return its run, or None when it is not an agent of the workflow on a task.

        Cursor writes neither the agent nor a time in the transcript. The agent comes from the call of the main agent
        whose prompt is in the first line of the subagent: the longest one. With no such call, the agent is None.
        The runs of a task follow one another: the time of the last change of the file gives their order.
        """
        try:
            if path not in self.first:
                with path.open(encoding="utf-8", errors="replace") as lines:
                    self.first[path] = _prompt(_text(json.loads(lines.readline())["message"]["content"]))
            prompt, found = self.first[path], TASK_FILE.search(self.first[path])
            if not found or not AGENT_ID.fullmatch(path.stem):
                return None
            main = path.parent.parent / f"{path.parent.parent.name}.jsonl"
            calls = sorted((len(text), agent) for agent, text in (self._started(main) if main.exists() else [])
                           if text and text in prompt)
            agent = calls[-1][1] if calls else None
            if agent is not None and agent not in AGENTS.values():
                return None
            stat = path.stat()
            try:
                finished = json.loads(_last_line(path)).get("type") in TURN_END
            except (ValueError, AttributeError):
                finished = False
        except (OSError, ValueError, LookupError, TypeError, AttributeError):
            return None
        return {"id": path.stem, "agent": agent, "feature": found[1], "task": found[2],
                "started": None, "finished": finished, "source": "cursor",
                "transcript": path, "updated": stat.st_mtime}

    def _runs(self):
        """Every run of an agent of the workflow in this project, oldest first, by agent id."""
        metas = sorted(meta for folder in _claude_folders(self.root) for meta in folder.glob("*/subagents/**/agent-*.meta.json"))
        cursor = sorted(path for folder in _cursor_folders(self.root)
                        for path in folder.glob("agent-transcripts/*/subagents/*.jsonl"))
        runs = [*(self._run(meta) for meta in metas), *(self._cursor_run(path) for path in cursor)]
        return {run["id"]: run for run in sorted(filter(None, runs), key=lambda run: run["started"] or run["updated"] or 0)}

    def transcript(self, agent_id):
        """What one agent was told, said, thought and did, and its summary. None when it is not a run of this project.

        The summary of a finished run is its last message, when no tool call comes after it: the output that the agent
        gives back to the main agent. It is None while the agent works."""
        if not isinstance(agent_id, str) or not AGENT_ID.fullmatch(agent_id):
            return None
        with self.lock:
            run = self._runs().get(agent_id)
        if run is None:
            return None
        try:
            steps = _steps(run["transcript"])
        except OSError:
            return None
        last = next((step for step in reversed(steps) if step["kind"] in ("text", "tool")), None)
        summary = last["text"] if run["finished"] and last and last["kind"] == "text" else None
        return {**{key: value for key, value in run.items() if key != "transcript"}, "steps": steps, "summary": summary}

    def _compare(self, feature):
        """Record what changed in a feature since the last look. The time of a change is the time of the file."""
        name = feature["feature"]
        now = {None: feature["status"], **{task["id"]: task["status"] for task in feature["tasks"]}}
        before, self.seen[name] = self.seen.get(name, now), now
        for key, status in now.items():
            if before.get(key, status) != status:
                self.since[name, key] = feature["updated"]
                self.events.insert(0, {"time": feature["updated"], "feature": name, "task": key,
                                       "from": before[key], "to": status})
        del self.events[MAX_EVENTS:]
        for task in feature["tasks"]:
            task["since"] = self.since.get((name, task["id"]))

    def snapshot(self):
        """Read every feature of the project. Return the features, the agents at work and the changes seen."""
        with self.lock:
            paths = sorted((self.root / "specs").glob("*/progress.json"))  # Two features of the same time: by name.
            features = sorted((_feature(self.root, path) for path in paths), key=lambda feature: -(feature["created"] or 0))
            runs = {}
            for run in self._runs().values():
                runs.setdefault((run["feature"], run["task"]), []).append(
                    {key: run[key] for key in ("id", "agent", "started", "finished", "source")})
            for feature in features:
                if "error" not in feature:
                    self._compare(feature)
                for task in feature.get("tasks", ()):
                    task["runs"] = runs.get((feature["feature"], task["id"]), [])
            agents = [{"agent": task["agent"], "feature": feature["feature"], "task": task["id"], "title": task["title"],
                       "rejections": task["rejections"], "worktree": task["worktree"], "since": task["since"]}
                      for feature in features for task in feature.get("tasks", ()) if task["agent"]]
            return {"project": self.root.name, "root": str(self.root), "time": time.time(),
                    "features": features, "agents": agents, "events": list(self.events)}


def server(root, host, port):
    """Return the HTTP server of a project, not started. `/` is the page and `/api/progress` is the snapshot."""
    view = View(root)

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            path = urlsplit(self.path).path
            data = (view.snapshot() if path == "/api/progress"
                    else view.transcript(path.removeprefix("/api/transcript/")) if path.startswith("/api/transcript/")
                    else None)
            if path == "/":
                self.answer(200, "text/html; charset=utf-8", PAGE.read_bytes())
            elif data is not None:
                self.answer(200, "application/json", json.dumps(data).encode())
            else:
                self.answer(404, "text/plain; charset=utf-8", b"Not found. The page is at /\n")

        def answer(self, code, kind, body):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *arguments):
            """Print nothing: the page asks once per second."""

    return ThreadingHTTPServer((host, port), Handler)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=".", help="project root (default: current folder)")
    parser.add_argument("--host", default="127.0.0.1", help="address to listen on (default: 127.0.0.1, this machine only)")
    parser.add_argument("--port", type=int, default=8765, help="port to listen on (default: 8765). 0 takes a free port")
    parser.add_argument("--open", action="store_true", help="open the page in the browser")
    args = parser.parse_args(argv)
    try:
        http = server(args.root, args.host, args.port)
    except OSError as error:
        print(f"ERROR: cannot listen on {args.host} port {args.port}: {error}. Give another port with --port.",
              file=sys.stderr)
        return 1
    address = f"http://{args.host}:{http.server_address[1]}/"
    print(f"TDD progress of {Path(args.root).resolve()}: {address} (Ctrl+C stops it)", flush=True)
    if args.open:
        webbrowser.open(address)
    try:
        http.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        http.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
