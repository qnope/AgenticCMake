find_package(nlohmann_json CONFIG REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Network)

add_executable(agentic_cmake_loader_tests)
target_sources(agentic_cmake_loader_tests PRIVATE
    main.cpp
    cmake_project_source_output_test.cpp
    cmake_project_source_test.cpp
    declared_settings_test.cpp
    external_dependencies_test.cpp
    file_api_reply_test.cpp
    file_api_settings_test.cpp
    file_fetcher_test.cpp
    project_loader_test.cpp
    presets_loader_test.cpp
    remote_url_test.cpp
    static_aliases_test.cpp
    static_commands_test.cpp
    static_conditions_test.cpp
    static_fallback_source_test.cpp
    static_qt_auto_test.cpp
    static_qt_commands_test.cpp
    static_reader_scope_test.cpp
    static_options_test.cpp
    static_reader_directory_test.cpp
    static_reader_test.cpp
    static_locked_calls_test.cpp
    static_reader_unknown_test.cpp
    static_target_settings_test.cpp
    temp_folder_test.cpp
    static_reader_test_helpers.h)
target_link_libraries(agentic_cmake_loader_tests PRIVATE
    AgenticCMake::loader Qt6::Network nlohmann_json::nlohmann_json GTest::gtest agentic_cmake_test_support)
target_compile_definitions(agentic_cmake_loader_tests PRIVATE
    AGENTIC_CMAKE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
agentic_cmake_apply_options(agentic_cmake_loader_tests)
target_precompile_headers(agentic_cmake_loader_tests REUSE_FROM agentic_cmake_pch_test_core)
# Each test runs in under 1 ms, except these, labelled "slow" (measured with ASan + UBSan, Debug):
# - ProjectLoader.*: runs a real cmake configure of a project without a language (90-160 ms).
# - CMakeProjectSource.*: runs the same real cmake configure through a CMakeProjectSource; one configures a
#   small C++ project (with compiler detection, about 400 ms) to get the effective settings of an executable;
#   those of a failed configure write a project on disk that the static reader reads back.
# - FileApiReply.*: writes and reads the File API JSON files on disk (1-6 ms), external_dependencies_test.cpp too.
# - LocalFileReader.*: writes and reads files on disk.
# - HttpFileReader.*: talks to a local QTcpServer over TCP; one test waits for a 200 ms timeout.
# - PresetsLoaderOnDisk.*: writes CMakePresets.json and the files it includes on disk, then reads them.
# - ProcessTempFolderDisk.*: writes a file under the folder of the process, then removes that folder.
set(agentic_cmake_slow_loader_tests "ProjectLoader.*:CMakeProjectSource.*:FileApiReply.*:LocalFileReader.*:HttpFileReader.*:PresetsLoaderOnDisk.*:ProcessTempFolderDisk.*")
agentic_cmake_add_gtest(agentic_cmake_loader_tests SLOW "${agentic_cmake_slow_loader_tests}")
