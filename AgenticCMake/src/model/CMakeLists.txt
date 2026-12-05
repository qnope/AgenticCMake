# The project model: Qt Core only (item models), never Gui or Widgets.
add_library(agentic_cmake_model STATIC)
add_library(AgenticCMake::model ALIAS agentic_cmake_model)
target_sources(agentic_cmake_model PRIVATE
    apply_command.cpp
    apply_command.h
    command.h
    command_stack.cpp
    command_stack.h
    edit_commands.cpp
    edit_commands.h
    external_filter.cpp
    external_filter.h
    fwd_decls.h
    graph_layout.cpp
    graph_layout.h
    new_project.cpp
    new_project.h
    package_guess.cpp
    package_guess.h
    project.cpp
    project.h
    project_editing.cpp
    project_editing.h
    project_edits.cpp
    project_edits.h
    preset_commands.cpp
    preset_commands.h
    preset_details_model.cpp
    preset_details_model.h
    preset_details_rows.cpp
    preset_details_rows.h
    presets_list_model.cpp
    presets_list_model.h
    project_writer.cpp
    project_workspace.cpp
    project_workspace.h
    project_writer.h
    project_tree_model.cpp
    project_tree_model.h
    table_model.h
    target_details_merge.cpp
    target_details_merge.h
    target_details_model.cpp
    target_details_model.h
    target_settings.h
    target_structure_edits.cpp
    target_structure_edits.h
    transitive_reduction.cpp
    transitive_reduction.h
    tree_model.h
    tree_node.h
    variable_commands.cpp
    variable_commands.h
    variables_model.cpp
    variables_model.h)
target_link_libraries(agentic_cmake_model PUBLIC Qt6::Core AgenticCMake::cmake AgenticCMake::pch_core
    PRIVATE AgenticCMake::vcpkg)
target_link_libraries(agentic_cmake_model PUBLIC AgenticCMake::presets)
target_include_directories(agentic_cmake_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_model)
target_precompile_headers(agentic_cmake_model REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_model PROPERTIES AUTOMOC OFF)
