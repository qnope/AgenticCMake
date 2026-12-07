# Every operation that creates, changes or deletes something in the project: Qt Core at most, never Gui or
# Widgets. It uses model, cmake, presets and vcpkg; model knows nothing about it.
add_library(agentic_cmake_tool STATIC)
add_library(AgenticCMake::tool ALIAS agentic_cmake_tool)
target_sources(agentic_cmake_tool PRIVATE
    apply_command.cpp
    apply_command.h
    command.h
    command_stack.cpp
    command_stack.h
    edit_commands.cpp
    edit_commands.h
    empty_folder.cpp
    empty_folder.h
    fwd_decls.h
    move_target_edit.cpp
    move_target_edit.h
    new_project.cpp
    new_project.h
    pending_folder_reader.cpp
    pending_folder_reader.h
    preset_commands.cpp
    preset_commands.h
    project_editing.cpp
    project_editing.h
    project_edits.cpp
    project_edits.h
    project_paths.cpp
    project_paths.h
    project_workspace.cpp
    project_workspace.h
    project_writer.cpp
    project_writer.h
    relocated_path.cpp
    relocated_path.h
    target_structure_edits.cpp
    target_structure_edits.h
    variable_commands.cpp
    variable_commands.h
    variable_editing.cpp
    variable_editing.h
    written_targets.cpp
    written_targets.h)
target_link_libraries(agentic_cmake_tool
    PUBLIC Qt6::Core AgenticCMake::cmake AgenticCMake::model AgenticCMake::presets AgenticCMake::pch_core
    PRIVATE AgenticCMake::vcpkg)
target_include_directories(agentic_cmake_tool PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_tool)
target_precompile_headers(agentic_cmake_tool REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_tool PROPERTIES AUTOMOC OFF)

# Variable editing (T2)
target_sources(agentic_cmake_tool PRIVATE
    variable_check.cpp
    variable_check.h)

# Target tools (T3)
target_sources(agentic_cmake_tool PRIVATE
    target_tools.cpp
    target_tools.h)

# Preset tools (T4)
target_sources(agentic_cmake_tool PRIVATE
    preset_tools.cpp
    preset_tools.h)

# Writing the moves (drag-move-and-inherits T7)
target_sources(agentic_cmake_tool PRIVATE
    move_writes.cpp
    move_writes.h
    moved_paths.cpp
    moved_paths.h
    package_writes.cpp
    package_writes.h)

# Read tools (T5)
target_sources(agentic_cmake_tool PRIVATE
    read_tools.cpp
    read_tools.h)

# ProjectTools facade (T6)
target_sources(agentic_cmake_tool PRIVATE
    project_tools.cpp
    project_tools.h
    project_tools_editing.cpp)

# Condition edits (target-conditions T9)
target_sources(agentic_cmake_tool PRIVATE
    condition_edits.cpp
    condition_edits.h)

# Project writer with conditions (target-conditions T11)
target_sources(agentic_cmake_tool PRIVATE
    condition_writer.cpp
    condition_writer.h)

# Option edits (target-conditions T10)
target_sources(agentic_cmake_tool PRIVATE
    option_edits.cpp
    option_edits.h
    option_usage.cpp
    option_usage.h)

# Condition and option tools (target-conditions T12)
target_sources(agentic_cmake_tool PRIVATE
    option_tools.cpp
    option_tools.h)

# Alias name check (alias-namespaces T4)
target_sources(agentic_cmake_tool PRIVATE
    alias_name.cpp
    alias_name.h)

# Alias edits (alias-namespaces T5)
target_sources(agentic_cmake_tool PRIVATE
    alias_edits.cpp
    alias_edits.h)

# Namespace edit (alias-namespaces T7)
target_sources(agentic_cmake_tool PRIVATE
    namespace_edit.cpp
    namespace_edit.h)

# Qt AUTOMOC / AUTOUIC / AUTORCC switches (qt-support T9)
target_sources(agentic_cmake_tool PRIVATE
    qt_auto_edits.cpp
    qt_auto_edits.h)

# Qt modules linked to a target (qt-support T10)
target_sources(agentic_cmake_tool PRIVATE
    qt_link_edits.cpp
    qt_link_edits.h)

# Move a folder (drag-move-and-inherits T6)
target_sources(agentic_cmake_tool PRIVATE
    move_folder_edit.cpp
    move_folder_edit.h)

# Reuse of precompiled headers (precompiled-headers T5)
target_sources(agentic_cmake_tool PRIVATE
    precompile_reuse_edits.cpp
    precompile_reuse_edits.h)

# Precompiled headers reuses on rename, delete and retype (precompiled-headers T6)
target_sources(agentic_cmake_tool PRIVATE
    precompile_reuse_cleanup.cpp
    precompile_reuse_cleanup.h)
