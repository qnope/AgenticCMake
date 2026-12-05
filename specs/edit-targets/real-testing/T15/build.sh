#!/bin/bash
# compiles rt.cpp against the libraries of build/test (sanitizer build)
set -e
E=$(cd "$(dirname "$0")" && pwd); W=$(cd "$E/../../../.." && pwd); B=$W/build/test/AgenticCMake/src
. /opt/conda-env/agentic-env.sh
Q=/opt/conda-env/include/qt6
/opt/conda-env/bin/x86_64-conda-linux-gnu-g++ -fPIC -std=c++26 -g -fsanitize=address,undefined -fno-omit-frame-pointer -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_TESTLIB_LIB \
  -I$W/AgenticCMake/src -I$B/ui \
  -isystem $Q/QtCore -isystem $Q/QtGui -isystem $Q/QtWidgets -isystem $Q/QtTest -isystem $Q -isystem /opt/conda-env/include \
  "$E/rt.cpp" -o "$E/rt" $B/gui/libagentic_cmake_gui.a $B/loader/libagentic_cmake_loader.a $B/model/libagentic_cmake_model.a \
  $B/vcpkg/libagentic_cmake_vcpkg.a $B/cmake/libagentic_cmake_cmake.a $B/settings/libagentic_cmake_settings.a \
  -L/opt/conda-env/lib -Wl,-rpath,/opt/conda-env/lib -lQt6Test -lQt6Widgets -lQt6Gui -lQt6Network -lQt6Core
