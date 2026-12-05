#!/bin/bash
# usage: run.sh <case> <source file> <op> <kind> <name> [new]
. ~/tools/env.sh
c=$1; src=$2; shift 2
d=/tmp/t5-real/v2/$c; rm -rf $d; mkdir -p $d
cp /tmp/t5-real/orig/CMakeLists.txt $d/; cp $src $d/CMakePresets.json
echo "== $c: $*"
if [ "$1" = delete ]; then /tmp/t5-real/tool refs $d/CMakePresets.json $2 $3; fi
/tmp/t5-real/tool "$1" $d/CMakePresets.json "${@:2}"; echo "tool rc=$?"
(cd $d && cmake --list-presets=all 2>&1); echo "cmake rc=$?"
