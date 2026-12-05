#!/bin/bash
# usage: run_scenario.sh <scenario>  -> copies project into out/<scenario>, applies the changes, diffs, configures and builds
E=$(cd "$(dirname "$0")" && pwd); s=$1
rm -rf "$E/out/$s" /tmp/t10build_$s; mkdir -p "$E/out"; cp -r "$E/project" "$E/out/$s"
"$E/writer_cli" "$E/project" "$s" "$E/out/$s" > "$E/out/$s.changes.txt" 2>&1; echo "writer exit $?" >> "$E/out/$s.changes.txt"
(cd "$E" && diff -ruN project "out/$s") > "$E/out/$s.diff"
