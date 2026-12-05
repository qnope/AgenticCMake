add_library(hidden_lib STATIC h.cpp)
target_compile_definitions(hidden_lib PUBLIC HIDDEN)
