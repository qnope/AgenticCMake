cmake_minimum_required(VERSION 3.20)
project(a1 LANGUAGES CXX)
add_library(core STATIC core.cpp)
add_subdirectory(app)
