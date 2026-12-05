cmake_minimum_required(VERSION 4.5)
project(p LANGUAGES CXX)
add_library(core STATIC)
target_sources(core PRIVATE main.cpp)
add_library(m INTERFACE)
add_library(n INTERFACE)
add_executable(app)
target_sources(app PRIVATE main.cpp)
target_link_libraries(app
    PUBLIC
        core
    PRIVATE
        m
        n
)
add_executable(q main.cpp)
add_executable(q1 main.cpp)
add_executable(q2 main.cpp)
target_compile_definitions(q
    PRIVATE
        "MSG=hello world"
        "L=a;b"
        "Q=say \"hi\""
        "F=f(x)"
        "BS=C:\\dev\\inc"
        "H=A#B"
        "T=a	b"
        "N=a
b"
        plain_value
        "W=a\\b c"
)
target_compile_definitions(q1 PRIVATE "BS=C:\\dev")
target_compile_definitions(q2 PRIVATE "H=#x")
add_library(sh SHARED main.cpp)
add_library(mo MODULE main.cpp)
add_library(ob OBJECT main.cpp)
add_library(ifc INTERFACE)
foreach(t app q q1 q2)
  get_target_property(v ${t} LINK_LIBRARIES)
  get_target_property(d ${t} COMPILE_DEFINITIONS)
  message(STATUS "${t} LINK_LIBRARIES=[${v}]")
  foreach(x IN LISTS d)
    message(STATUS "${t} DEF=[${x}]")
  endforeach()
endforeach()
get_target_property(il app INTERFACE_LINK_LIBRARIES)
message(STATUS "app INTERFACE_LINK_LIBRARIES=[${il}]")
