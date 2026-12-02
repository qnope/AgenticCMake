# library dir
add_library(core STATIC core.cpp)

add_library(headers INTERFACE)
target_link_libraries(core PUBLIC headers)
