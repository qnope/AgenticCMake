find_package(nlohmann_json CONFIG REQUIRED)

add_executable(agentic_cmake_loader_tests)
target_sources(agentic_cmake_loader_tests PRIVATE
    main.cpp
    external_dependencies_test.cpp
    file_api_reply_test.cpp
    project_loader_test.cpp
    remote_url_test.cpp)
target_link_libraries(agentic_cmake_loader_tests PRIVATE
    AgenticCMake::loader nlohmann_json::nlohmann_json GTest::gtest)
target_compile_definitions(agentic_cmake_loader_tests PRIVATE
    AGENTIC_CMAKE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
agentic_cmake_apply_options(agentic_cmake_loader_tests)
target_precompile_headers(agentic_cmake_loader_tests REUSE_FROM agentic_cmake_pch_core)
# Each test runs in under 1 ms, except these, labelled "slow" (measured with ASan + UBSan, Debug):
# - ProjectLoader.*: runs a real cmake configure of a project without a language (90-160 ms).
# - FileApiReply.*: writes and reads the File API JSON files on disk (1-6 ms), external_dependencies_test.cpp too.
set(agentic_cmake_slow_loader_tests "ProjectLoader.*:FileApiReply.*")
gtest_discover_tests(agentic_cmake_loader_tests TEST_FILTER "-${agentic_cmake_slow_loader_tests}")
gtest_discover_tests(agentic_cmake_loader_tests TEST_FILTER "${agentic_cmake_slow_loader_tests}"
    PROPERTIES LABELS slow TIMEOUT 60)
