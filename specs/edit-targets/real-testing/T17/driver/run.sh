#!/bin/bash
# usage: run.sh <empty parent folder> <outdir>
. /opt/conda-env/agentic-env.sh
HERE=$(cd "$(dirname "$0")" && pwd)
APP=/home/user/AgenticCMake/build/test/AgenticCMake/src/app/AgenticCMake
mkdir -p "$1" "$2"
export T17_RENAME="${T17_RENAME:-1}" T17_TYPE="${T17_TYPE:-Static library}"
export T17_CLEAR_SELECTION="${T17_CLEAR_SELECTION:-0}"
export T17_PARENT="$1" T17_OUT="$2"
export LD_PRELOAD="$QT_ROOT_DIR/lib/libasan.so.8:$HERE/libinject.so" ASAN_OPTIONS=detect_leaks=0
export HOME=/tmp/t17_home
timeout 300 "$APP"
echo "exit=$?"
