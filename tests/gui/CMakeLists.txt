add_executable(agentic_cmake_gui_tests)
target_sources(agentic_cmake_gui_tests PRIVATE
    main.cpp
    build_folder_filter_test.cpp
    choice_list_test.cpp
    cmake_file_view_test.cpp
    cmake_highlighter_test.cpp
    condition_dialog_test.cpp
    dependency_graph_panel_test.cpp
    dependency_graph_scene_test.cpp
    link_package_dialog_test.cpp
    new_preset_dialog_test.cpp
    new_target_dialog_test.cpp
    output_panel_test.cpp
    presets_panel_test.cpp
    presets_use_test.cpp
    main_window_test.cpp
    new_project_dialog_test.cpp
    new_project_main_window_test.cpp
    open_project_dialog_test.cpp
    open_read_only_dialog_test.cpp
    palette_test.cpp
    project_tree_panel_test.cpp
    target_details_panel_test.cpp
    target_edit_controls_test.cpp
    target_header_test.cpp
    theme_test.cpp
    variable_delegate_test.cpp
    visibility_delegate_test.cpp
    variables_panel_test.cpp)
target_link_libraries(agentic_cmake_gui_tests PRIVATE AgenticCMake::gui GTest::gtest)
agentic_cmake_apply_options(agentic_cmake_gui_tests)
target_precompile_headers(agentic_cmake_gui_tests REUSE_FROM agentic_cmake_pch_widgets)
# Headless: one QCoreApplication in main.cpp, no widget, no display needed.
# OpenProjectDialog.* and BuildFolderFilter.* create folders on disk: about 1 ms, labelled "slow".
# OpenReadOnlyDialogDisk.* creates a CMakeLists.txt on disk: about 1 ms, labelled "slow".
# NewProjectDialogDisk.* checks a new project folder on disk: about 1 ms, labelled "slow".
# NewProjectOpeningDisk.* writes a new project on disk, then plans its configure: about 1 ms, labelled "slow".
# PresetsUseDisk.* runs the real cmake: configures a project with a preset, runs a command with QProcess.
# ThemeChoice.* writes a QSettings file in a temporary folder: about 1 ms, labelled "slow".
set(agentic_cmake_slow_gui_tests "OpenProjectDialog.*:OpenReadOnlyDialogDisk.*:BuildFolderFilter.*:ThemeChoice.*:NewProjectDialogDisk.*:NewProjectOpeningDisk.*:PresetsUseDisk.*")
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "-${agentic_cmake_slow_gui_tests}" DISCOVERY_MODE PRE_TEST)
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "${agentic_cmake_slow_gui_tests}"
    PROPERTIES LABELS slow TIMEOUT 60 DISCOVERY_MODE PRE_TEST)
