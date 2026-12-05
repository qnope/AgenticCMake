cmake_minimum_required(VERSION 3.28)
project(t9_real_test CXX)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)
set(T9 ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
add_executable(t9_real_test main.cpp)
target_compile_features(t9_real_test PRIVATE cxx_std_26)
target_include_directories(t9_real_test PRIVATE ${T9}/AgenticCMake/src ${T9}/build/test/AgenticCMake/src/ui)
target_compile_options(t9_real_test PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(t9_real_test PRIVATE -fsanitize=address,undefined)
target_link_libraries(t9_real_test PRIVATE
  ${T9}/build/test/AgenticCMake/src/gui/libagentic_cmake_gui.a
  ${T9}/build/test/AgenticCMake/src/model/libagentic_cmake_model.a
  ${T9}/build/test/AgenticCMake/src/cmake/libagentic_cmake_cmake.a
  Qt6::Widgets Qt6::Test)
