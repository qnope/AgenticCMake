add_executable(agentic_cmake_tool_tests)
target_sources(agentic_cmake_tool_tests PRIVATE
    main.cpp
    apply_command_test.cpp
    apply_command_disk.h
    apply_moves_disk_test.cpp
    project_writer_moves_test.cpp
    command_stack_test.cpp
    edit_commands_test.cpp
    empty_folder_test.cpp
    move_target_edit_test.cpp
    new_project_test.cpp
    preset_commands_test.cpp
    project_editing_test.cpp
    project_edits_test.cpp
    project_writer_test.cpp
    relocated_path_test.cpp
    target_details_edit_test.cpp
    target_details_refresh_test.cpp
    target_details_test_helpers.h
    target_structure_edits_test.cpp
    variable_commands_test.cpp
    variable_editing_test.cpp
    written_targets_test.cpp)
target_link_libraries(agentic_cmake_tool_tests PRIVATE AgenticCMake::tool GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_tool_tests)
target_precompile_headers(agentic_cmake_tool_tests REUSE_FROM agentic_cmake_pch_test_core)

# Each test runs in under 1 ms, except these, labelled "slow":
# - ProjectEditsDisk.*: writes a source file on disk to check whether an added source exists.
# - NewProjectDisk.*: checks and writes the folders and files of a new project on disk.
# - TargetStructureEditsDisk.*: creates a directory on disk to check whether a new subdirectory exists.
# - ApplyCommandDisk.*: writes, restores and deletes the files of a project on disk.
# - PresetCommandsDisk.*: writes, undoes and redoes the edits of a CMakePresets.json on disk.
# - ProjectToolsDisk.*: applies the edits of a project, writes its presets and creates a new project on disk.
set(agentic_cmake_slow_tool_tests "ProjectEditsDisk.*:NewProjectDisk.*:TargetStructureEditsDisk.*:ApplyCommandDisk.*:PresetCommandsDisk.*:ProjectToolsDisk.*")
agentic_cmake_add_gtest(agentic_cmake_tool_tests SLOW "${agentic_cmake_slow_tool_tests}")

# Variable editing (T2)
target_sources(agentic_cmake_tool_tests PRIVATE
    variable_check_test.cpp)

# Target tools (T3)
target_sources(agentic_cmake_tool_tests PRIVATE
    target_tools_test.cpp)

# Preset tools (T4)
target_sources(agentic_cmake_tool_tests PRIVATE
    preset_tools_test.cpp)

# Read tools (T5)
target_sources(agentic_cmake_tool_tests PRIVATE
    read_tools_test.cpp)

# ProjectTools facade (T6)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_tools_disk_test.cpp
    project_tools_test.cpp
    project_tools_test_helpers.h)

# The tools of the panels of the main window (T7)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_tools_panel_test.cpp)

# Condition edits (target-conditions T9)
target_sources(agentic_cmake_tool_tests PRIVATE
    condition_edits_test.cpp)

# Option edits (target-conditions T10)
target_sources(agentic_cmake_tool_tests PRIVATE
    option_edits_test.cpp
    option_test_project.h
    option_usage_test.cpp)

# Condition and option tools (target-conditions T12)
target_sources(agentic_cmake_tool_tests PRIVATE
    option_tools_test.cpp
    edit_tools_test_helpers.h)

# Project writer with conditions (target-conditions T11)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_writer_conditions_test.cpp
    project_writer_options_test.cpp
    project_writer_test_files.h)

# Lines of the user kept by the project writer (target-conditions FIX1)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_writer_kept_lines_test.cpp)

# Layout of a rewritten target (target-conditions FIX2)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_writer_layout_test.cpp)

# Alias name check (alias-namespaces T4)
target_sources(agentic_cmake_tool_tests PRIVATE
    alias_name_test.cpp)

# Alias edits (alias-namespaces T5)
target_sources(agentic_cmake_tool_tests PRIVATE
    alias_edits_test.cpp)

# Namespace edit (alias-namespaces T7)
target_sources(agentic_cmake_tool_tests PRIVATE
    namespace_edit_test.cpp)

# Alias and namespace tools (alias-namespaces T9)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_tools_alias_test.cpp)

# Qt AUTOMOC / AUTOUIC / AUTORCC switches (qt-support T9)
target_sources(agentic_cmake_tool_tests PRIVATE
    qt_auto_edits_test.cpp)

# Qt modules linked to a target (qt-support T10)
target_sources(agentic_cmake_tool_tests PRIVATE
    qt_link_edits_test.cpp)

# Move a folder (drag-move-and-inherits T6)
target_sources(agentic_cmake_tool_tests PRIVATE
    move_folder_edit_test.cpp)

# Move tools (drag-move-and-inherits T9)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_tools_move_test.cpp)

# Reuse of precompiled headers (precompiled-headers T5)
target_sources(agentic_cmake_tool_tests PRIVATE
    precompile_reuse_edits_test.cpp)

# Writing of the precompiled headers (precompiled-headers T3)
target_sources(agentic_cmake_tool_tests PRIVATE
    project_writer_precompile_test.cpp)

# Precompiled header edits (precompiled-headers T4)
target_sources(agentic_cmake_tool_tests PRIVATE
    precompile_header_edits_test.cpp)

# Precompiled headers reuses on rename, delete and retype (precompiled-headers T6)
target_sources(agentic_cmake_tool_tests PRIVATE
    precompile_reuse_structure_test.cpp)

# Target tools on the reuse of precompiled headers (precompiled-headers T8)
target_sources(agentic_cmake_tool_tests PRIVATE
    target_tools_precompile_test.cpp)
