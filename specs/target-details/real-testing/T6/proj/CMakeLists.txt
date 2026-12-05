cmake_minimum_required(VERSION 3.20)
project(Demo LANGUAGES CXX)

# top level comment
# padding line 1
# padding line 2

add_subdirectory(libs/core)
add_subdirectory(libs/util)
add_subdirectory(app)

add_library(top_iface INTERFACE)
target_compile_features(top_iface INTERFACE cxx_std_20)
