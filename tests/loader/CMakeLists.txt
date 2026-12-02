find_package(nlohmann_json CONFIG REQUIRED)

add_executable(agentic_cmake_loader_tests)
target_sources(agentic_cmake_loader_tests PRIVATE
    main.cpp
    file_api_reply_test.cpp
    project_loader_test.cpp)
target_link_libraries(agentic_cmake_loader_tests PRIVATE
    AgenticCMake::loader nlohmann_json::nlohmann_json GTest::gtest)
target_compile_definitions(agentic_cmake_loader_tests PRIVATE
    AGENTIC_CMAKE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(agentic_cmake_loader_tests PRIVATE cxx_std_26)
target_precompile_headers(agentic_cmake_loader_tests REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_loader_tests PROPERTIES CXX_EXTENSIONS OFF)
# Every test of this folder is labelled "slow" (measured with ASan + UBSan, Debug):
# - ProjectLoader.*: runs a real cmake configure (300-420 ms), or a failing one (15 ms).
# - FileApiReply.*: writes and reads the File API JSON files on disk (1-6 ms).
gtest_discover_tests(agentic_cmake_loader_tests TEST_FILTER "ProjectLoader.*:FileApiReply.*"
    PROPERTIES LABELS slow TIMEOUT 60)
