cmake_minimum_required(VERSION 4.0)
project(t10real CXX)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(nlohmann_json REQUIRED)
add_executable(t10real main.cpp)
target_compile_features(t10real PRIVATE cxx_std_26)
target_compile_options(t10real PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(t10real PRIVATE -fsanitize=address,undefined)
target_include_directories(t10real PRIVATE /home/user/AgenticCMake/.worktrees/cmake-presets/T10/AgenticCMake/src)
target_link_libraries(t10real PRIVATE /home/user/AgenticCMake/.worktrees/cmake-presets/T10/build/test/AgenticCMake/src/model/libagentic_cmake_model.a
  /home/user/AgenticCMake/.worktrees/cmake-presets/T10/build/test/AgenticCMake/src/presets/libagentic_cmake_presets.a
  /home/user/AgenticCMake/.worktrees/cmake-presets/T10/build/test/AgenticCMake/src/vcpkg/libagentic_cmake_vcpkg.a
  /home/user/AgenticCMake/.worktrees/cmake-presets/T10/build/test/AgenticCMake/src/cmake/libagentic_cmake_cmake.a
  /home/user/AgenticCMake/.worktrees/cmake-presets/T10/build/test/AgenticCMake/src/pch/libagentic_cmake_pch_core.a
  Qt6::Widgets nlohmann_json::nlohmann_json)
