add_executable(agentic_cmake_gui_tests)
target_sources(agentic_cmake_gui_tests PRIVATE
    main.cpp
    build_folder_filter_test.cpp
    cmake_file_view_test.cpp
    cmake_highlighter_test.cpp
    dependency_graph_scene_test.cpp
    main_window_test.cpp
    open_project_dialog_test.cpp
    palette_test.cpp
    project_tree_panel_test.cpp
    theme_test.cpp
    variables_panel_test.cpp)
target_link_libraries(agentic_cmake_gui_tests PRIVATE AgenticCMake::gui GTest::gtest)
target_compile_features(agentic_cmake_gui_tests PRIVATE cxx_std_26)
target_precompile_headers(agentic_cmake_gui_tests REUSE_FROM agentic_cmake_pch_widgets)
set_target_properties(agentic_cmake_gui_tests PROPERTIES CXX_EXTENSIONS OFF)
# Headless: one QCoreApplication in main.cpp, no widget, no display needed.
# OpenProjectDialog.* and BuildFolderFilter.* create folders on disk: about 1 ms, labelled "slow".
# ThemeChoice.* writes a QSettings file in a temporary folder: about 1 ms, labelled "slow".
set(agentic_cmake_slow_gui_tests "OpenProjectDialog.*:BuildFolderFilter.*:ThemeChoice.*")
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "-${agentic_cmake_slow_gui_tests}" DISCOVERY_MODE PRE_TEST)
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "${agentic_cmake_slow_gui_tests}"
    PROPERTIES LABELS slow TIMEOUT 60 DISCOVERY_MODE PRE_TEST)
