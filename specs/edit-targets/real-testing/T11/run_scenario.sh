#!/bin/bash
# usage: run_scenario.sh <scenario> : copies project/ into out/<scenario>/project, runs apply_cli, diffs
E=$(cd "$(dirname "$0")" && pwd); O=$E/out/$1
rm -rf "$O"; mkdir -p "$O"; cp -r "$E/project" "$O/project"; cp -r "$E/project" "$O/original"
[ "$1" = unwritable ] && echo "not a dir" > "$O/project/app/gen"
. /opt/conda-env/agentic-env.sh
"$E/apply_cli" "$1" "$O/project" "$O/build" "$E/stubs" 2>&1 | tee "$O/run.log"
echo "exit=${PIPESTATUS[0]}" | tee -a "$O/run.log"
for s in after_apply after_undo after_redo; do
  [ -d "$O/$s" ] && (cd "$O" && diff -ruN original $s > $s.diff; echo "$s.diff: $(wc -l < $s.diff) lines")
done
(cd "$O" && diff -ruN original project > final.diff; echo "final.diff: $(wc -l < final.diff) lines")
