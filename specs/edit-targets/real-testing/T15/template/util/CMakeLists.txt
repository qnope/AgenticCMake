add_library(util STATIC util.cpp)
target_link_libraries(util PUBLIC Threads::Threads)
target_compile_definitions(util PRIVATE ${DEFS})
