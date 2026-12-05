cmake_minimum_required(VERSION 4.5)
project(demo LANGUAGES CXX)

add_library(core SHARED)
target_sources(core PRIVATE core.cpp)
target_include_directories(core PUBLIC inc)
target_compile_definitions(core PRIVATE A=1)
target_compile_options(core PRIVATE -Wall)
target_compile_features(core PUBLIC cxx_std_26)
target_link_libraries(core PUBLIC m)
# a comment between calls

target_link_libraries(core PUBLIC $<BUILD_INTERFACE:m>)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE core)
