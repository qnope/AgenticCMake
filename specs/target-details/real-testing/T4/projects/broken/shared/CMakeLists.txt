add_library(shared_lib STATIC s.cpp)
target_compile_definitions(shared_lib PUBLIC SHARED_DEF)
