add_executable(agentic_cmake_model_tests)
target_sources(agentic_cmake_model_tests PRIVATE
    main.cpp
    apply_command_test.cpp
    command_stack_test.cpp
    edit_commands_test.cpp
    external_filter_test.cpp
    graph_layout_test.cpp
    new_project_test.cpp
    package_guess_test.cpp
    project_editing_test.cpp
    project_edits_test.cpp
    project_writer_test.cpp
    project_test.cpp
    preset_commands_test.cpp
    preset_details_edit_test.cpp
    preset_details_model_test.cpp
    preset_details_test_helpers.h
    presets_list_model_test.cpp
    project_tree_model_test.cpp
    table_model_test.cpp
    target_details_edit_test.cpp
    target_details_model_test.cpp
    target_details_refresh_test.cpp
    target_details_test_helpers.h
    target_structure_edits_test.cpp
    tree_model_test.cpp
    variable_commands_test.cpp
    variables_model_test.cpp)
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest)
agentic_cmake_apply_options(agentic_cmake_model_tests)
target_precompile_headers(agentic_cmake_model_tests REUSE_FROM agentic_cmake_pch_core)
# Each test runs in under 1 ms, except these, labelled "slow":
# - ProjectEditsDisk.*: writes a source file on disk to check whether an added source exists.
# - NewProjectDisk.*: checks and writes the folders and files of a new project on disk.
# - TargetStructureEditsDisk.*: creates a directory on disk to check whether a new subdirectory exists.
# - ApplyCommandDisk.*: writes, restores and deletes the files of a project on disk.
# - PresetCommandsDisk.*: writes, undoes and redoes the edits of a CMakePresets.json on disk.
set(agentic_cmake_slow_model_tests "ProjectEditsDisk.*:NewProjectDisk.*:TargetStructureEditsDisk.*:ApplyCommandDisk.*:PresetCommandsDisk.*")
gtest_discover_tests(agentic_cmake_model_tests TEST_FILTER "-${agentic_cmake_slow_model_tests}")
gtest_discover_tests(agentic_cmake_model_tests TEST_FILTER "${agentic_cmake_slow_model_tests}"
    PROPERTIES LABELS slow TIMEOUT 60)
