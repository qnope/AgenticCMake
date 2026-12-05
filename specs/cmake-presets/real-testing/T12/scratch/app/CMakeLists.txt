add_executable(myapp)
target_sources(myapp PRIVATE main.cpp)
target_link_libraries(myapp PRIVATE mylib)
