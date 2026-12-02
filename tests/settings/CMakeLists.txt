add_executable(agentic_cmake_settings_tests)
target_sources(agentic_cmake_settings_tests PRIVATE
    main.cpp
    theme_setting_test.cpp)
target_link_libraries(agentic_cmake_settings_tests PRIVATE AgenticCMake::settings GTest::gtest)
target_compile_features(agentic_cmake_settings_tests PRIVATE cxx_std_26)
target_precompile_headers(agentic_cmake_settings_tests REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_settings_tests PROPERTIES CXX_EXTENSIONS OFF)
# ThemeSetting.* writes a QSettings file in a temporary folder: about 1 ms, labelled "slow".
gtest_discover_tests(agentic_cmake_settings_tests TEST_FILTER "ThemeSetting.*"
    PROPERTIES LABELS slow TIMEOUT 60)
