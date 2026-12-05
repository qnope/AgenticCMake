#!/bin/bash
# compiles rt.cpp against the libraries of build/test (sanitizer build)
E=$(cd "$(dirname "$0")" && pwd); W=$(cd "$E/../../../.." && pwd); B=$W/build/test/AgenticCMake/src
. /opt/conda-env/agentic-env.sh
Q=/opt/conda-env/include/qt6
/opt/conda-env/bin/x86_64-conda-linux-gnu-g++ -fPIC -std=c++26 -g -fsanitize=address,undefined -I$W/AgenticCMake/src \
  -isystem $Q/QtCore -isystem $Q/QtGui -isystem $Q/QtWidgets -isystem $Q -isystem /opt/conda-env/include \
  "$E/rt.cpp" -o "$E/rt" $B/loader/libagentic_cmake_loader.a $B/model/libagentic_cmake_model.a \
  $B/vcpkg/libagentic_cmake_vcpkg.a $B/cmake/libagentic_cmake_cmake.a \
  -L/opt/conda-env/lib -Wl,-rpath,/opt/conda-env/lib -lQt6Widgets -lQt6Gui -lQt6Network -lQt6Core
