add_executable(tool)
target_sources(tool PRIVATE main.cpp)
target_link_libraries(tool PRIVATE lib)
