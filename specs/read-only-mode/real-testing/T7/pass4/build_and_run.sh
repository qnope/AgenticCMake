#!/bin/bash
# How the evidence was produced: build the worktree with ~/bin/actest, then link read_project.cpp against its libs.
S=/home/claude/AgenticCMake/.worktrees/read-only-mode/T7/AgenticCMake/src; B=/tmp/build-1cbd18ba/AgenticCMake/src; E=$(dirname "$0")
g++-14 -std=c++26 -g -fsanitize=address,undefined -fPIC -I$S $(pkg-config --cflags Qt6Core Qt6Network) $E/read_project.cpp -o /tmp/t7p4_read_project \
  $B/loader/libagentic_cmake_loader.a $B/model/libagentic_cmake_model.a $B/cmake/libagentic_cmake_cmake.a $B/pch/libagentic_cmake_pch_core.a $(pkg-config --libs Qt6Core Qt6Network)
# /tmp/t7p4_read_project a1|a2|a2root|<folder>|<url>   (ASAN_OPTIONS=detect_leaks=0 for https)
