add_library(core STATIC ../a.c)
add_library(util INTERFACE)
add_library(plug_${BACKEND} INTERFACE)
target_link_libraries(plug_${BACKEND} INTERFACE util)
