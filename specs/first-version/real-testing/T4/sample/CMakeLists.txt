cmake_minimum_required(VERSION 3.28)
project(Sample CXX)

add_subdirectory(lib)
add_subdirectory(app)
add_custom_target(docs
    COMMAND ${CMAKE_COMMAND} -E echo docs)
