add_executable(app main.c)
target_link_libraries(app PRIVATE core Threads::Threads ximp thirdlib foo m -pthread)
