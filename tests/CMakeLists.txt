find_package(GTest CONFIG REQUIRED)

# Registers the GoogleTest executable <target> with plain add_test: one ctest
# entry runs all its tests in one process, instead of one process per test
# (gtest_discover_tests), which starts Qt, ASan and UBSan once for each test.
# SLOW <filter>: the tests matching the GoogleTest filter run in a second entry,
# <target>_slow, labelled "slow" with a TIMEOUT; the first entry runs the others.
function(agentic_cmake_add_gtest target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "SLOW" "")
    if(NOT DEFINED arg_SLOW)
        add_test(NAME ${target} COMMAND ${target})
        return()
    endif()
    add_test(NAME ${target} COMMAND ${target} "--gtest_filter=-${arg_SLOW}")
    add_test(NAME ${target}_slow COMMAND ${target} "--gtest_filter=${arg_SLOW}")
    set_tests_properties(${target}_slow PROPERTIES LABELS slow TIMEOUT 60)
endfunction()

# The precompiled headers of the tests come first: every test executable reuses one.
add_subdirectory(pch)

# One test executable per folder, each with its own main.cpp. Each test runs in
# under 1 ms; the ones that cannot are labelled "slow" in the folder's CMakeLists.txt.
add_subdirectory(support)
add_subdirectory(cmake)
add_subdirectory(model)
add_subdirectory(tool)
add_subdirectory(loader)
add_subdirectory(settings)
add_subdirectory(vcpkg)
add_subdirectory(presets)
add_subdirectory(ai)
add_subdirectory(gui)
