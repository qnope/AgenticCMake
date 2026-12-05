#!/bin/bash
# usage: build_copy.sh <scenario> : configure + build out/<scenario> with real cmake 4.5 and the stub packages
E=$(cd "$(dirname "$0")" && pwd); s=$1; b=/tmp/t10build_$s; rm -rf $b
/usr/local/bin/cmake -S "$E/out/$s" -B $b -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH="$E/stubs" > "$E/out/$s.build.log" 2>&1 && /usr/local/bin/cmake --build $b >> "$E/out/$s.build.log" 2>&1
echo "exit $?" >> "$E/out/$s.build.log"
