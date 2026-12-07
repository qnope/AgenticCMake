# The project model: Qt Core only (item models), never Gui or Widgets.
add_library(agentic_cmake_model STATIC)
add_library(AgenticCMake::model ALIAS agentic_cmake_model)
target_sources(agentic_cmake_model PRIVATE
    cache_variable_choices.cpp
    cache_variable_choices.h
    cmake_problems_model.cpp
    cmake_problems_model.h
    disk_moves.cpp
    disk_moves.h
    external_filter.cpp
    external_filter.h
    fwd_decls.h
    graph_layout.cpp
    graph_layout.h
    inherits_choices.cpp
    inherits_choices.h
    option_rows.cpp
    option_rows.h
    package_guess.cpp
    package_guess.h
    pending_project.h
    project.cpp
    project.h
    preset_details_model.cpp
    preset_details_model.h
    preset_details_rows.cpp
    preset_details_rows.h
    presets_list_model.cpp
    presets_list_model.h
    project_tree_model.cpp
    project_tree_model.h
    qt_auto.h
    qt_file_kind.cpp
    qt_file_kind.h
    qt_switch_state.cpp
    qt_switch_state.h
    table_model.h
    target_details_merge.cpp
    target_details_merge.h
    target_details_model.cpp
    target_details_model.h
    target_settings.h
    transitive_reduction.cpp
    transitive_reduction.h
    tree_model.h
    tree_node.h
    variables_model.cpp
    variables_model.h)
target_link_libraries(agentic_cmake_model PUBLIC Qt6::Core AgenticCMake::cmake AgenticCMake::pch_core)
target_link_libraries(agentic_cmake_model PUBLIC AgenticCMake::presets)
target_include_directories(agentic_cmake_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_model)
target_precompile_headers(agentic_cmake_model REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_model PROPERTIES AUTOMOC OFF)
