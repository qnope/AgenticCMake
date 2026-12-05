add_library(core STATIC)
target_sources(core PRIVATE core.cpp core.h)
target_link_libraries(core PUBLIC Qt6::Core)
