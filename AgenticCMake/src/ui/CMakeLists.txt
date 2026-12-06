# The Qt Designer forms of gui/, wrapped into ui_*.h headers. A custom command only
# runs for a target of its own directory, so the headers belong to this interface
# target, which gui/ links: the public headers of gui/ include them.
qt_wrap_ui(agentic_cmake_ui_headers
    cache_variable_dialog.ui
    cmake_file_view.ui
    condition_dialog.ui
    configuration_panel.ui
    dependency_graph_panel.ui
    link_package_dialog.ui
    main_window.ui
    namespace_dialog.ui
    new_preset_dialog.ui
    new_project_dialog.ui
    new_target_dialog.ui
    open_project_dialog.ui
    open_read_only_dialog.ui
    option_dialog.ui
    preset_details_panel.ui
    presets_panel.ui
    project_tree_panel.ui
    prompt_panel.ui
    qt_switches.ui
    target_details_panel.ui
    value_condition_dialog.ui
    variables_panel.ui)
add_library(agentic_cmake_ui INTERFACE)
add_library(AgenticCMake::ui ALIAS agentic_cmake_ui)
target_sources(agentic_cmake_ui PRIVATE ${agentic_cmake_ui_headers})
target_include_directories(agentic_cmake_ui INTERFACE ${CMAKE_CURRENT_BINARY_DIR})
