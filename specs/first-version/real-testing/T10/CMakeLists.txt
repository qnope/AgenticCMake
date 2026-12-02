cmake_minimum_required(VERSION 4.5)
project(T10Demo LANGUAGES CXX)
set(AGENTIC_CMAKE_BUILD_TESTS OFF)
add_subdirectory(/Users/amorrier/Programmation/AgenticCMake/.worktrees/first-version/T10 agentic)

add_executable(demo demo.cpp)
target_link_libraries(demo PRIVATE AgenticCMake::gui)
target_compile_features(demo PRIVATE cxx_std_26)
set_target_properties(demo PROPERTIES CXX_EXTENSIONS OFF)
