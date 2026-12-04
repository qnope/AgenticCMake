other_dir_func(lib_from_other_file)
include(${CMAKE_CURRENT_SOURCE_DIR}/../other/make_target.cmake)
add_library(lib_direct INTERFACE)
cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL add_custom_target top_deferred_from_lib COMMAND echo deferred)
