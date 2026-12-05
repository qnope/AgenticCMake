cmake_minimum_required(VERSION 4.5)
project(sample LANGUAGES CXX)

add_library(core STATIC)
target_sources(core PRIVATE core.cpp)

add_subdirectory(app)
