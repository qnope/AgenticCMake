add_executable(agentic_cmake_model_tests)
target_sources(agentic_cmake_model_tests PRIVATE
    main.cpp
    command_stack_test.cpp
    external_filter_test.cpp
    graph_layout_test.cpp
    package_guess_test.cpp
    project_test.cpp
    project_tree_model_test.cpp
    table_model_test.cpp
    target_details_model_test.cpp
    tree_model_test.cpp
    variables_model_test.cpp)
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest)
agentic_cmake_apply_options(agentic_cmake_model_tests)
target_precompile_headers(agentic_cmake_model_tests REUSE_FROM agentic_cmake_pch_core)
# Each test runs in under 1 ms: none is labelled "slow".
gtest_discover_tests(agentic_cmake_model_tests)
