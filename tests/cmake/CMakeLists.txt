find_package(nlohmann_json CONFIG REQUIRED)

add_executable(agentic_cmake_cmake_tests)
target_sources(agentic_cmake_cmake_tests PRIVATE
    main.cpp
    block_condition_test.cpp
    alias_call_test.cpp
    build_folder_test.cpp
    call_extent_test.cpp
    call_format_test.cpp
    command_parser_test.cpp
    condition_test.cpp
    condition_blocks_test.cpp
    cmake_cache_test.cpp
    configure_command_test.cpp
    configure_runner_test.cpp
    file_api_query_test.cpp
    find_package_edit_test.cpp
    option_edit_test.cpp
    subdirectory_condition_test.cpp
    target_rewrite_test.cpp
    variable_expansion_test.cpp)
target_link_libraries(agentic_cmake_cmake_tests PRIVATE AgenticCMake::cmake nlohmann_json::nlohmann_json GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_cmake_tests)
target_precompile_headers(agentic_cmake_cmake_tests REUSE_FROM agentic_cmake_pch_test_core)
# Each test runs in under 1 ms, except these, labelled "slow" (measured with ASan + UBSan, Debug):
# - ConfigureRunner.*: starts a real process, cmake or a shell (3-55 ms).
# - FileApiQuery.*: writes the File API query files on disk (1-6 ms).
# - CleanBuildFolder.*: creates and removes folders and files on disk.
set(agentic_cmake_slow_cmake_tests "ConfigureRunner.*:FileApiQuery.*:CleanBuildFolder.*")
agentic_cmake_add_gtest(agentic_cmake_cmake_tests SLOW "${agentic_cmake_slow_cmake_tests}")

# AUTO* text edits (qt-support T9)
target_sources(agentic_cmake_cmake_tests PRIVATE
    qt_auto_edit_test.cpp)

# Qt components of find_package (qt-support T10)
target_sources(agentic_cmake_cmake_tests PRIVATE
    find_package_components_test.cpp)

# Precompiled headers call (precompiled-headers T3)
target_sources(agentic_cmake_cmake_tests PRIVATE
    precompile_call_test.cpp)

# CMake messages and build folder clean (configuration-panel T1)
target_sources(agentic_cmake_cmake_tests PRIVATE
    clean_build_folder_test.cpp
    cmake_messages_test.cpp)
