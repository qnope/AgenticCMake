add_executable(agentic_cmake_presets_tests)
target_sources(agentic_cmake_presets_tests PRIVATE
    main.cpp
    cache_variable_edit_test.cpp
    preset_condition_test.cpp
    preset_delete_test.cpp
    preset_edits_test.cpp
    preset_inheritance_test.cpp
    preset_macros_test.cpp
    preset_references_fixtures.h
    preset_references_test.cpp
    preset_run_command_test.cpp
    presets_file_test.cpp
    presets_version_test.cpp)
target_link_libraries(agentic_cmake_presets_tests PRIVATE AgenticCMake::presets GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_presets_tests)
target_precompile_headers(agentic_cmake_presets_tests REUSE_FROM agentic_cmake_pch_test_core)
agentic_cmake_add_gtest(agentic_cmake_presets_tests)
