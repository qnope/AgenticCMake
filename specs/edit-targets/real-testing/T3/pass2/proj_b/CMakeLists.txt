cmake_minimum_required(VERSION 4.5)
project(p LANGUAGES CXX)
function(show)
  message(STATUS "args=[${ARGV}] argc=${ARGC}")
endfunction()
add_executable(app)
add_library(core2 STATIC)
add_library(core3 SHARED)
add_library(core4 MODULE)
add_library(core5 OBJECT)
add_library(core6 INTERFACE)
target_sources(app PRIVATE main.cpp)
show(app main.cpp)
show(app
    Z0
    PUBLIC
        P1
        P2
    PRIVATE
        R1
    INTERFACE
        I1
        I2
)
show(app INTERFACE I1)
foreach(t core2 core3 core4 core5 core6)
  get_target_property(ty ${t} TYPE)
  message(STATUS "${t} TYPE=${ty}")
endforeach()
get_target_property(ty app TYPE)
message(STATUS "app TYPE=${ty}")
