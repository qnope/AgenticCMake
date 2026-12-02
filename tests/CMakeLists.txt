find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB agentic_cmake_model_tests CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/model/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/*.cpp)

add_executable(agentic_cmake_model_tests ${agentic_cmake_model_tests})
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest_main)
target_compile_features(agentic_cmake_model_tests PRIVATE cxx_std_26)
set_target_properties(agentic_cmake_model_tests PROPERTIES CXX_EXTENSIONS OFF)
gtest_discover_tests(agentic_cmake_model_tests)
