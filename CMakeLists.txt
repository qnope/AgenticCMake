cmake_minimum_required(VERSION 4.5)

project(AgenticCMake VERSION 0.1.0 LANGUAGES CXX)

option(AGENTIC_CMAKE_BUILD_TESTS "Build the Agentic CMake tests" ${PROJECT_IS_TOP_LEVEL})

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

add_subdirectory(AgenticCMake)

if(AGENTIC_CMAKE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
