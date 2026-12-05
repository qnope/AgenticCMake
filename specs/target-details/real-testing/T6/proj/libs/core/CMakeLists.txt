# core directory
# line 2
# line 3
# line 4
# line 5
# line 6
add_library(core STATIC
    core.cpp
    core.h)
target_link_libraries(core PUBLIC top_iface)
