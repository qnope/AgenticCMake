cmake_minimum_required(VERSION 4.5)
project(t LANGUAGES NONE)
add_library(app INTERFACE)
add_library(a INTERFACE)
add_library(b INTERFACE)
target_link_libraries(app
    a
    INTERFACE
        b
)
get_target_property(v app INTERFACE_COMPILE_DEFINITIONS)
message(STATUS "defs=[${v}]")
