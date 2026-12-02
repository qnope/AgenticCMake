find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB agentic_cmake_model_tests CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/model/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/*.cpp)

add_executable(agentic_cmake_model_tests ${agentic_cmake_model_tests})
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest_main)
target_compile_definitions(agentic_cmake_model_tests PRIVATE
    AGENTIC_CMAKE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(agentic_cmake_model_tests PRIVATE cxx_std_26)
set_target_properties(agentic_cmake_model_tests PROPERTIES CXX_EXTENSIONS OFF)
gtest_discover_tests(agentic_cmake_model_tests)

file(GLOB agentic_cmake_gui_tests CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/gui/*.cpp)
add_executable(agentic_cmake_gui_tests ${agentic_cmake_gui_tests})
target_link_libraries(agentic_cmake_gui_tests PRIVATE AgenticCMake::gui GTest::gtest_main)
target_compile_features(agentic_cmake_gui_tests PRIVATE cxx_std_26)
set_target_properties(agentic_cmake_gui_tests PROPERTIES CXX_EXTENSIONS OFF)
# vcpkg's Qt on macOS ships only the cocoa platform plugin; elsewhere run without a display.
if(APPLE)
    gtest_discover_tests(agentic_cmake_gui_tests DISCOVERY_MODE PRE_TEST)
else()
    gtest_discover_tests(agentic_cmake_gui_tests
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        DISCOVERY_MODE PRE_TEST)
endif()
