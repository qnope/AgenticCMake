#!/bin/bash
# usage: build_cli.sh : compiles writer_cli.cpp against the libraries of build/test (sanitizer build)
E=$(cd "$(dirname "$0")" && pwd); W=$(cd "$E/../../../.." && pwd); B=$W/build/test
. /opt/conda-env/agentic-env.sh
/opt/conda-env/bin/x86_64-conda-linux-gnu-g++ -fPIC -std=c++26 -g -fsanitize=address,undefined -DQT_CORE_LIB -I$W/AgenticCMake/src -isystem /opt/conda-env/include/qt6/QtCore -isystem /opt/conda-env/include/qt6 -isystem /opt/conda-env/include \
  "$E/writer_cli.cpp" -o "$E/writer_cli" \
  $B/AgenticCMake/src/loader/libagentic_cmake_loader.a $B/AgenticCMake/src/model/libagentic_cmake_model.a \
  $B/AgenticCMake/src/vcpkg/libagentic_cmake_vcpkg.a $B/AgenticCMake/src/cmake/libagentic_cmake_cmake.a \
  -L/opt/conda-env/lib -Wl,-rpath,/opt/conda-env/lib -lQt6Network -lQt6Core
