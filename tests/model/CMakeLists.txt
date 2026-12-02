add_executable(agentic_cmake_model_tests)
target_sources(agentic_cmake_model_tests PRIVATE
    main.cpp
    graph_layout_test.cpp
    project_test.cpp
    project_tree_model_test.cpp
    table_model_test.cpp
    tree_model_test.cpp
    variables_model_test.cpp)
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest)
target_compile_features(agentic_cmake_model_tests PRIVATE cxx_std_26)
target_precompile_headers(agentic_cmake_model_tests REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_model_tests PROPERTIES CXX_EXTENSIONS OFF)
# Each test runs in under 1 ms: none is labelled "slow".
gtest_discover_tests(agentic_cmake_model_tests)
