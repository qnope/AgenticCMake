#!/bin/bash
# usage: run.sh <case> <source file> <op> <kind> <name> [new]   (rerun after merge a7b5679, tool relinked)
. ~/tools/env.sh >/dev/null 2>&1
E=/home/user/AgenticCMake/.worktrees/cmake-presets/T5/specs/cmake-presets/real-testing/T5/rerun2
c=$1; src=$2; shift 2
d=/tmp/t5-real/v3/$c; rm -rf $d; mkdir -p $d
cp /tmp/t5-real/orig/CMakeLists.txt $d/; cp $src $d/CMakePresets.json
echo "== $c: $*"
if [ "$1" = delete ]; then /tmp/t5-real/tool refs $d/CMakePresets.json $2 $3; fi
/tmp/t5-real/tool "$1" $d/CMakePresets.json "${@:2}"; echo "tool rc=$?"
(cd $d && cmake --list-presets=all 2>&1); echo "cmake rc=$?"
cp $d/CMakePresets.json $E/$c.CMakePresets.json
