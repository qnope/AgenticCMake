add_executable(agentic_cmake_settings_tests)
target_sources(agentic_cmake_settings_tests PRIVATE
    main.cpp
    provider_config_test.cpp
    theme_setting_test.cpp)
target_link_libraries(agentic_cmake_settings_tests PRIVATE AgenticCMake::settings GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_settings_tests)
target_precompile_headers(agentic_cmake_settings_tests REUSE_FROM agentic_cmake_pch_test_core)
# ThemeSetting.* writes a QSettings file in a temporary folder: about 1 ms, labelled "slow".
agentic_cmake_add_gtest(agentic_cmake_settings_tests SLOW "ThemeSetting.*")
