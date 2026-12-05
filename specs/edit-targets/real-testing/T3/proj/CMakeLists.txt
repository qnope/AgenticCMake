cmake_minimum_required(VERSION 4.5)
project(t LANGUAGES CXX)
add_executable(app main.cpp)
add_library(core STATIC lib.cpp)
add_library(m INTERFACE)
add_library(n INTERFACE)
add_library(hdr INTERFACE)
target_link_libraries(app
    PUBLIC
        core
    PRIVATE
        m
        n
)
# (no-visibility target_sources is invalid CMake by nature, skipped)
target_include_directories(core PUBLIC include)
target_compile_definitions(app
    PUBLIC
        P1
    PRIVATE
        R1
        R2
    INTERFACE
        I1
)
target_include_directories(hdr
    INTERFACE
        a
        b
)
target_compile_definitions(app PRIVATE "A=hello world")
target_compile_definitions(app PRIVATE "L=a;b")
target_compile_definitions(app PRIVATE "MSG=\"hi\"")
target_compile_definitions(app PRIVATE "F(x)=x")
target_compile_definitions(app PRIVATE "P=C:\\a b")
target_compile_definitions(app
    PUBLIC
        "X=1 2"
    PRIVATE
        "Y=\"q\""
        "Z=a;b"
        "W=(w)"
)
foreach(p COMPILE_DEFINITIONS INTERFACE_COMPILE_DEFINITIONS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES SOURCES INCLUDE_DIRECTORIES)
  get_target_property(v app ${p})
  message(STATUS "app ${p} = [${v}]")
endforeach()
get_target_property(v hdr INTERFACE_INCLUDE_DIRECTORIES)
message(STATUS "hdr IID = [${v}]")
get_target_property(v core INTERFACE_INCLUDE_DIRECTORIES)
message(STATUS "core IID = [${v}]")
