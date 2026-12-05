cmake_minimum_required(VERSION 4.5)
project(demo LANGUAGES CXX)

# The application, keep this comment
add_executable(app)
target_sources(app PRIVATE main.cpp)
target_link_libraries(app PRIVATE core m)

if(WIN32)
    target_compile_definitions(app PRIVATE ON_WINDOWS)
endif()

add_library(core)
target_sources(core PRIVATE core.cpp)
