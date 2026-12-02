#!/usr/bin/env python3
"""Lists the #include of a source tree and fails on any include outside the allowed list.

Allowed everywhere: generated ui_*.h, gtest/gtest.h, nlohmann/json.hpp and OS
headers (POSIX such as errno.h / Win32). Qt headers are allowed only under src/qt/.
Build folders, specs/, prototype/, .worktrees/, .git/, .venv/ and tests/tools/data
are not scanned.
Usage: count_includes.py <tree>
"""
import os
import pathlib
import re
import sys

SOURCE_SUFFIXES = {".cpp", ".cppm", ".h", ".hpp", ".ixx", ".cxx", ".cc"}
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)
ALLOWED = {"gtest/gtest.h", "nlohmann/json.hpp"}
OS_HEADERS = {"unistd.h", "fcntl.h", "spawn.h", "signal.h", "pthread.h", "dlfcn.h",
              "poll.h", "errno.h", "windows.h", "Windows.h", "process.h", "io.h"}
OS_PREFIXES = ("sys/",)


def is_qt_header(header):
    return header.startswith("Q")


def is_allowed(header, path):
    name = header.rsplit("/", 1)[-1]
    if name.startswith("ui_") and name.endswith(".h"):
        return True
    if header in ALLOWED or header in OS_HEADERS or header.startswith(OS_PREFIXES):
        return True
    return is_qt_header(header) and "src/qt/" in path.as_posix()


SKIPPED_DIRS = {"specs", "prototype", ".worktrees", ".git", ".venv"}
SKIPPED_PATHS = {("tests", "tools", "data")}


def is_skipped_dir(directory, relative_parts):
    name = directory.name
    return (name in SKIPPED_DIRS or name.startswith(("build", "cmake-build-"))
            or relative_parts in SKIPPED_PATHS
            or (directory / "CMakeCache.txt").is_file())


def source_files(tree):
    sources = []
    for directory, subdirs, files in os.walk(tree):
        directory = pathlib.Path(directory)
        subdirs[:] = sorted(name for name in subdirs if not is_skipped_dir(
            directory / name, (directory / name).relative_to(tree).parts))
        sources += [directory / name for name in sorted(files)
                    if pathlib.Path(name).suffix in SOURCE_SUFFIXES]
    return sources


def includes_per_file(sources):
    for path in sources:
        headers = INCLUDE.findall(path.read_text(encoding="utf-8", errors="replace"))
        if headers:
            yield path, headers


def main(argv):
    if len(argv) != 2:
        print("usage: count_includes.py <tree>", file=sys.stderr)
        return 2
    tree = pathlib.Path(argv[1])
    if not tree.is_dir():
        print(f"error: {tree} is not a directory", file=sys.stderr)
        return 2
    sources = source_files(tree)
    if not sources:
        print(f"error: no source file in {tree}", file=sys.stderr)
        return 2
    forbidden = []
    total = 0
    for path, headers in includes_per_file(sources):
        relative = path.relative_to(tree).as_posix()
        print(f"{relative}: {len(headers)}")
        for header in headers:
            print(f"    {header}")
            if not is_allowed(header, path.relative_to(tree)):
                forbidden.append((relative, header))
        total += len(headers)
    print(f"total: {total}")
    for relative, header in forbidden:
        print(f"forbidden include in {relative}: {header}", file=sys.stderr)
    return 1 if forbidden else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
