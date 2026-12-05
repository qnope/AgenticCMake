add_executable(app main.cpp)
target_link_libraries(app PRIVATE core Threads::Threads)
target_compile_definitions(app PRIVATE ${DEFS} APP_PLAIN=1)
target_include_directories(app PRIVATE include)
