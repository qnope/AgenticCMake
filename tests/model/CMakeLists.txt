add_executable(agentic_cmake_model_tests)
target_sources(agentic_cmake_model_tests PRIVATE
    main.cpp
    cache_variable_choices_test.cpp
    cmake_problems_model_test.cpp
    disk_moves_test.cpp
    external_filter_test.cpp
    graph_layout_test.cpp
    inherits_choices_test.cpp
    option_rows_test.cpp
    package_guess_test.cpp
    project_test.cpp
    qt_file_kind_test.cpp
    qt_switch_state_test.cpp
    preset_details_edit_test.cpp
    preset_details_inherits_test.cpp
    preset_details_model_test.cpp
    preset_details_test_helpers.h
    presets_list_model_test.cpp
    project_tree_model_test.cpp
    table_model_test.cpp
    target_details_model_test.cpp
    target_details_precompile_test.cpp
    transitive_reduction_test.cpp
    tree_model_test.cpp
    variables_model_test.cpp)
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_model_tests)
target_precompile_headers(agentic_cmake_model_tests REUSE_FROM agentic_cmake_pch_test_core)
# Each test runs in under 1 ms.
agentic_cmake_add_gtest(agentic_cmake_model_tests)
