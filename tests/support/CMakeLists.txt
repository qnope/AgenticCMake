# Helpers shared by the test executables of every tests/ folder.
find_package(Qt6 REQUIRED COMPONENTS Core)
add_library(agentic_cmake_test_support STATIC)
target_sources(agentic_cmake_test_support PRIVATE
    temp_folder.cpp
    temp_folder.h)
target_include_directories(agentic_cmake_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(agentic_cmake_test_support PUBLIC Qt6::Core)
agentic_cmake_apply_options(agentic_cmake_test_support)
target_precompile_headers(agentic_cmake_test_support REUSE_FROM agentic_cmake_pch_core)
