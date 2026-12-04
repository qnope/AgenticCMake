# app directory
helper_add_library(app_helper_lib)

outside_make_target(app_outside)
helper_macro_target(app_macro)
helper_nested(app_nested)

add_executable(app_direct
    main.cpp)
