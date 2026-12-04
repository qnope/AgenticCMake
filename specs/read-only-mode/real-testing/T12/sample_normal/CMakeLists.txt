cmake_minimum_required(VERSION 3.20)
project(Demo LANGUAGES CXX)

option(DEMO_TOOLS "Build the demo tools" ON)
set(DEMO_LEVEL "3" CACHE STRING "Verbosity level of the demo")

add_subdirectory(lib)

add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE core m)

if(DEMO_TOOLS)
  add_executable(tool tool.cpp)
  target_link_libraries(tool PRIVATE core)
endif()

if(WIN32)
  add_executable(wintool tool.cpp)
  target_link_libraries(wintool PRIVATE core)
endif()
