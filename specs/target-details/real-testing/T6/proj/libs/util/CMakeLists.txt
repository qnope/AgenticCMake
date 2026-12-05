# util directory
# line 2
add_library(util STATIC util.cpp)
target_link_libraries(util PUBLIC core)
