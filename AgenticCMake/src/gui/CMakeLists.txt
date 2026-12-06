# The widgets of gui/, built on the Qt Designer forms of ui/.
add_library(agentic_cmake_gui STATIC)
add_library(AgenticCMake::gui ALIAS agentic_cmake_gui)
target_sources(agentic_cmake_gui PRIVATE
    app_icon.cpp
    app_icon.h
    build_folder_filter.cpp
    build_folder_filter.h
    cache_variable_dialog.cpp
    cache_variable_dialog.h
    choice_list.cpp
    choice_list.h
    cmake_file_view.cpp
    cmake_file_view.h
    cmake_highlighter.cpp
    cmake_highlighter.h
    condition_dialog.cpp
    condition_dialog.h
    dependency_graph_panel.cpp
    dependency_graph_panel.h
    dependency_graph_scene.cpp
    dependency_graph_scene.h
    edit_actions.cpp
    edit_actions.h
    fwd_decls.h
    graph_view.cpp
    graph_view.h
    inherits_delegate.cpp
    inherits_delegate.h
    link_package_dialog.cpp
    link_package_dialog.h
    namespace_dialog.cpp
    namespace_dialog.h
    new_target_dialog.cpp
    new_target_dialog.h
    option_dialog.cpp
    option_dialog.h
    main_window.cpp
    main_window.h
    main_window_editing.cpp
    main_window_prompt.cpp
    main_window_theme.cpp
    new_preset_dialog.cpp
    new_preset_dialog.h
    new_project_dialog.cpp
    new_project_dialog.h
    open_project_dialog.cpp
    open_project_dialog.h
    open_read_only_dialog.cpp
    open_read_only_dialog.h
    output_panel.cpp
    output_panel.h
    palette.cpp
    palette.h
    preset_details_panel.cpp
    preset_details_panel.h
    preset_command_runner.cpp
    preset_command_runner.h
    presets_controller.cpp
    presets_controller.h
    presets_panel.cpp
    presets_panel.h
    presets_use.cpp
    presets_use.h
    project_tree_panel.cpp
    project_tree_panel.h
    prompt_panel.cpp
    prompt_panel.h
    qt_modules_model.cpp
    qt_modules_model.h
    qt_switches_panel.cpp
    qt_switches_panel.h
    read_only_open.cpp
    read_only_open.h
    target_details_condition.cpp
    target_details_panel.cpp
    target_details_panel.h
    target_edit_controls.cpp
    target_edit_controls.h
    target_header.cpp
    target_header.h
    target_selection_link.cpp
    target_selection_link.h
    theme.cpp
    theme.h
    tree_drop.cpp
    tree_drop.h
    value_condition_dialog.cpp
    value_condition_dialog.h
    value_condition_dialog_widget.cpp
    variable_delegate.cpp
    variable_delegate.h
    visibility_delegate.cpp
    visibility_delegate.h
    variables_panel.cpp
    variables_panel.h
    variables_panel_options.cpp)
agentic_cmake_add_logo_resources(agentic_cmake_gui)
target_include_directories(agentic_cmake_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(agentic_cmake_gui PUBLIC AgenticCMake::presets)
target_link_libraries(agentic_cmake_gui PRIVATE AgenticCMake::vcpkg)
target_link_libraries(agentic_cmake_gui
    PUBLIC AgenticCMake::ai AgenticCMake::loader AgenticCMake::tool AgenticCMake::settings AgenticCMake::ui AgenticCMake::pch_widgets
    Qt6::Widgets)
agentic_cmake_apply_options(agentic_cmake_gui)
target_precompile_headers(agentic_cmake_gui REUSE_FROM agentic_cmake_pch_widgets)
set_target_properties(agentic_cmake_gui PROPERTIES AUTOMOC OFF AUTOUIC OFF)
