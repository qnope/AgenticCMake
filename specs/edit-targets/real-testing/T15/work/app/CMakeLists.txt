# the application
add_executable(app2)
target_sources(app2
    PRIVATE
        main.cpp
        extra.cpp
)
target_include_directories(app2 PRIVATE include)
target_compile_features(app2 PRIVATE cxx_std_23)
target_link_libraries(app2
    PUBLIC
        core
    PRIVATE
        util
)
