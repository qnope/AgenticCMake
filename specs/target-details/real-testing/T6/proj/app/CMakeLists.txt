# app directory
# a
# b
# c
# d
# e
# f
# g
# h
# i
add_executable(demo_app
    main.cpp)
target_link_libraries(demo_app PRIVATE util core)
add_executable(demo_tool main.cpp)
target_link_libraries(demo_tool PRIVATE core)
