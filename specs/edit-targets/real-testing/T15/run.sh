#!/bin/bash
# copies template/ to work/, configures it, then runs rt offscreen
E=$(cd "$(dirname "$0")" && pwd)
. /opt/conda-env/agentic-env.sh
export QT_QPA_PLATFORM=offscreen
rm -rf "$E/work" "$E/shots"; mkdir -p "$E/shots"; cp -r "$E/template" "$E/work"
cmake -S "$E/work" -B "$E/work/build" > "$E/initial_configure.log" 2>&1 || echo "initial configure failed"
"$E/rt" "$E/work" "$E/shots"
