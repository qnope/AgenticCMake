add_library(core STATIC core.cpp core.h)
add_library(demo::core ALIAS core)
target_include_directories(core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/detail>)
target_compile_options(core PRIVATE -Wall $<$<CONFIG:Debug>:-O0>)
