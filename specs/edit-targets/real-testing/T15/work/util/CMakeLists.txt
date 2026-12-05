add_library(util SHARED)
target_sources(util PRIVATE util.cpp)
target_compile_definitions(util PRIVATE ${DEFS})
