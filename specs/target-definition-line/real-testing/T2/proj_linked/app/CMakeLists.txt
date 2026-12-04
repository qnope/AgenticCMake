# The application
add_executable(app
    main.cpp
    util.cpp
    util.h)
target_compile_features(app PRIVATE cxx_std_20)
target_link_libraries(app PRIVATE tricky)
