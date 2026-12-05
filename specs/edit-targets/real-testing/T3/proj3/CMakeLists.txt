cmake_minimum_required(VERSION 4.5)
project(t3 LANGUAGES NONE)
add_library(app INTERFACE)
add_library(app2 INTERFACE)
add_library(a INTERFACE)
add_library(b INTERFACE)
target_include_directories(app INTERFACE C:\dev\include)
target_compile_definitions(app INTERFACE A#B)
target_compile_definitions(app INTERFACE T=a	b)
target_link_libraries(app
    a
    INTERFACE
        b
)
target_link_libraries(app2
    a
    b
)
get_target_property(v app INTERFACE_COMPILE_DEFINITIONS)
message(STATUS "defs=[${v}]")
