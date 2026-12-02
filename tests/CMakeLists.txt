find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB agentic_cmake_model_tests CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/model/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/*.cpp)

add_executable(agentic_cmake_model_tests ${agentic_cmake_model_tests})
target_link_libraries(agentic_cmake_model_tests PRIVATE AgenticCMake::model GTest::gtest_main)
target_compile_definitions(agentic_cmake_model_tests PRIVATE
    AGENTIC_CMAKE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(agentic_cmake_model_tests PRIVATE cxx_std_26)
set_target_properties(agentic_cmake_model_tests PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON)
# Each test runs in under 1 ms, except these, labelled "slow" (measured with ASan + UBSan, Debug):
# - ProjectLoader.*: runs a real cmake configure (300-420 ms), or a failing one (15 ms).
# - ConfigureRunner.*: starts a real process, cmake or a shell (3-55 ms).
# - FileApiReply.*, FileApiQuery.*: write and read the File API JSON files on disk (1-6 ms).
set(agentic_cmake_slow_tests "ProjectLoader.*:ConfigureRunner.*:FileApiReply.*:FileApiQuery.*")
gtest_discover_tests(agentic_cmake_model_tests TEST_FILTER "-${agentic_cmake_slow_tests}")
gtest_discover_tests(agentic_cmake_model_tests TEST_FILTER "${agentic_cmake_slow_tests}"
    PROPERTIES LABELS slow TIMEOUT 60)

file(GLOB agentic_cmake_gui_tests CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/gui/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/settings/*.cpp)
add_executable(agentic_cmake_gui_tests ${agentic_cmake_gui_tests})
target_link_libraries(agentic_cmake_gui_tests PRIVATE AgenticCMake::gui GTest::gtest)
target_compile_features(agentic_cmake_gui_tests PRIVATE cxx_std_26)
set_target_properties(agentic_cmake_gui_tests PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON)
# Headless: one QCoreApplication in gui/main.cpp, no widget, no display needed.
# OpenProjectDialog.* and BuildFolderFilter.* create folders on disk: about 1 ms, labelled "slow".
# ThemeSetting.* and ThemeChoice.* write a QSettings file in a temporary folder: about 1 ms, labelled "slow".
set(agentic_cmake_slow_gui_tests "OpenProjectDialog.*:BuildFolderFilter.*:ThemeSetting.*:ThemeChoice.*")
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "-${agentic_cmake_slow_gui_tests}" DISCOVERY_MODE PRE_TEST)
gtest_discover_tests(agentic_cmake_gui_tests TEST_FILTER "${agentic_cmake_slow_gui_tests}"
    PROPERTIES LABELS slow TIMEOUT 60 DISCOVERY_MODE PRE_TEST)

# tools/count_includes.py: the test starts Python processes on fixture trees
# in tests/tools/data (about 100 ms), labelled "slow".
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME tools.count_includes
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/count_includes_test.py)
    set_tests_properties(tools.count_includes PROPERTIES LABELS slow TIMEOUT 60)
endif()
