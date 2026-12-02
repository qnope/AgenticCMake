cmake_minimum_required(VERSION 3.20)
# LANGUAGES NONE: no compiler detection, so a configure takes about 100 ms
# instead of 300 ms. INTERFACE libraries need no language and still give the
# targets, their dependency and the two directories that the tests check.
project(fixture LANGUAGES NONE)
add_subdirectory(lib)
add_library(app INTERFACE)
target_link_libraries(app INTERFACE greet)
