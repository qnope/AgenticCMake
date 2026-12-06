add_executable(agentic_cmake_vcpkg_tests)
target_sources(agentic_cmake_vcpkg_tests PRIVATE
    main.cpp
    manifest_features_test.cpp
    qt_ports_test.cpp
    vcpkg_manifest_test.cpp)
target_link_libraries(agentic_cmake_vcpkg_tests PRIVATE AgenticCMake::vcpkg GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_vcpkg_tests)
target_precompile_headers(agentic_cmake_vcpkg_tests REUSE_FROM agentic_cmake_pch_test_core)
agentic_cmake_add_gtest(agentic_cmake_vcpkg_tests)
