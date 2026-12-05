add_library(core STATIC core.cpp)
add_library(headers INTERFACE)
target_include_directories(headers INTERFACE inc)
