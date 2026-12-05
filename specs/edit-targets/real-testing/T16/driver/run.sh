#!/bin/bash
# usage: run.sh <scenario> <name> <parent> <outdir> [open_first]
. /opt/conda-env/agentic-env.sh
HERE=$(cd "$(dirname "$0")" && pwd)
APP=/home/user/AgenticCMake/.worktrees/edit-targets/T16/build/test/AgenticCMake/src/app/AgenticCMake
mkdir -p "$4"
export T16_SCENARIO="$1" T16_NAME="$2" T16_PARENT="$3" T16_OUT="$4" T16_OPEN_FIRST="$5"
export LD_PRELOAD="$QT_ROOT_DIR/lib/libasan.so.8:$HERE/libinject.so" ASAN_OPTIONS=detect_leaks=0
export HOME=/tmp/t16_home
timeout 120 "$APP"
echo "exit=$?"
