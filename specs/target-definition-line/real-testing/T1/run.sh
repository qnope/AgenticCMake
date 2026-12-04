#!/bin/sh
# Builds the probe against the loader of build/local and runs it on the test projects.
E=$(cd "$(dirname "$0")" && pwd); W=$E/../../../..; B=$W/build/local/AgenticCMake/src
export PATH=$HOME/.local/bin:$PATH
g++-14 -std=c++26 -fsanitize=address,undefined -fPIC -I$W/AgenticCMake/src $(pkg-config --cflags Qt6Core) $E/probe.cpp -o $E/probe \
  $B/loader/libagentic_cmake_loader.a $B/model/libagentic_cmake_model.a $B/cmake/libagentic_cmake_cmake.a \
  $B/pch/libagentic_cmake_pch_core.a $(pkg-config --libs Qt6Core)
$E/probe $E/proj > $E/probe_output.txt
$E/probe $E/qtproj > $E/probe_qt_output.txt
$E/probe --reply $E/nobt > $E/probe_no_backtrace_output.txt
