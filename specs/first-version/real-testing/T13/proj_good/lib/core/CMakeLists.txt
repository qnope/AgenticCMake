add_library(core STATIC core.cpp)
add_library(utils STATIC utils.cpp)
target_link_libraries(core PUBLIC utils)
