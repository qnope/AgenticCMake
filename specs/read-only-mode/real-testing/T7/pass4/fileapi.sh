#!/bin/bash
# usage: t7_fileapi.sh <src> <build> [cmake args]  -> prints target names from the File API reply
S=$1; B=$2; shift 2
rm -rf $B; mkdir -p $B/.cmake/api/v1/query && touch $B/.cmake/api/v1/query/codemodel-v2
~/tools/bin/cmake -S $S -B $B -G Ninja "$@" > $B.log 2>&1; echo cmake_exit=$?
python3 -c "
import json,glob
f=glob.glob('$B/.cmake/api/v1/reply/codemodel-v2-*.json')[0]
d=json.load(open(f)); print(sorted(t['name'] for t in d['configurations'][0]['targets']))"
