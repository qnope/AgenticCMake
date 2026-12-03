cmake_minimum_required(VERSION 3.25)
project(DefLine CXX)
include(cmake/helpers.cmake)
include(/home/claude/AgenticCMake/.worktrees/target-definition-line/T1/specs/target-definition-line/real-testing/T1/outside/outside_helpers.cmake)

add_executable(top_exe main.cpp)
add_subdirectory(app)
add_subdirectory(other)
add_subdirectory(lib)
