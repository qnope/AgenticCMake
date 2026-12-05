add_executable(app main.cpp)
target_link_libraries(app PRIVATE core util)

add_executable(app2 main2.cpp)
target_link_libraries(app2 PRIVATE core)
