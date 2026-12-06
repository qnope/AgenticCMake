# The precompiled headers of the tests: the ones of the code (core_pch.h,
# widgets_pch.h) plus GoogleTest, which every test file includes and which is
# otherwise parsed again for each of them. Each is built once and reused by the
# test executables with target_precompile_headers(REUSE_FROM).

# Standard + Qt Core + GoogleTest: cmake, model, tool, loader, settings, vcpkg and presets tests.
add_library(agentic_cmake_pch_test_core STATIC)
target_sources(agentic_cmake_pch_test_core PRIVATE test_core_pch.cpp)
target_link_libraries(agentic_cmake_pch_test_core PUBLIC AgenticCMake::pch_core GTest::gtest)
agentic_cmake_apply_options(agentic_cmake_pch_test_core)
target_precompile_headers(agentic_cmake_pch_test_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/test_core_pch.h)
set_target_properties(agentic_cmake_pch_test_core PROPERTIES AUTOMOC OFF)

# Standard + Qt Core + Qt Widgets + GoogleTest: gui tests.
add_library(agentic_cmake_pch_test_widgets STATIC)
target_sources(agentic_cmake_pch_test_widgets PRIVATE test_widgets_pch.cpp)
target_link_libraries(agentic_cmake_pch_test_widgets PUBLIC AgenticCMake::pch_widgets GTest::gtest)
agentic_cmake_apply_options(agentic_cmake_pch_test_widgets)
target_precompile_headers(agentic_cmake_pch_test_widgets PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/test_widgets_pch.h)
set_target_properties(agentic_cmake_pch_test_widgets PROPERTIES AUTOMOC OFF)
