cmake_minimum_required(VERSION 3.28)
project(t3_driver CXX)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)
set(W /home/claude/AgenticCMake/.worktrees/external-dependencies/T3)
set(B ${W}/build/test/AgenticCMake/src)
add_executable(t3_driver main.cpp)
target_compile_features(t3_driver PRIVATE cxx_std_26)
target_compile_options(t3_driver PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(t3_driver PRIVATE -fsanitize=address,undefined)
target_include_directories(t3_driver PRIVATE ${W}/AgenticCMake/src ${B}/ui)
target_link_libraries(t3_driver PRIVATE ${B}/gui/libagentic_cmake_gui.a ${B}/loader/libagentic_cmake_loader.a
  ${B}/model/libagentic_cmake_model.a ${B}/cmake/libagentic_cmake_cmake.a ${B}/settings/libagentic_cmake_settings.a
  ${B}/pch/libagentic_cmake_pch_core.a ${B}/pch/libagentic_cmake_pch_widgets.a Qt6::Widgets Qt6::Gui Qt6::Core Qt6::Test)
