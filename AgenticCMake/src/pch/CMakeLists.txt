# The precompiled header of the core folders (standard + Qt Core), built once
# and reused by cmake/, model/, loader/, settings/ and their tests.
add_library(agentic_cmake_pch_core STATIC)
add_library(AgenticCMake::pch_core ALIAS agentic_cmake_pch_core)
target_sources(agentic_cmake_pch_core PRIVATE core_pch.cpp)
target_link_libraries(agentic_cmake_pch_core PUBLIC Qt6::Core)
target_compile_features(agentic_cmake_pch_core PUBLIC cxx_std_26)
target_precompile_headers(agentic_cmake_pch_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core_pch.h)
set_target_properties(agentic_cmake_pch_core PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF)

# The precompiled header of the widgets layer (standard + Qt Core + Qt Gui + Qt Widgets),
# built once and reused by gui/, app/ and the gui tests.
add_library(agentic_cmake_pch_widgets STATIC)
add_library(AgenticCMake::pch_widgets ALIAS agentic_cmake_pch_widgets)
target_sources(agentic_cmake_pch_widgets PRIVATE widgets_pch.cpp)
target_link_libraries(agentic_cmake_pch_widgets PUBLIC Qt6::Widgets)
target_include_directories(agentic_cmake_pch_widgets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(agentic_cmake_pch_widgets PUBLIC cxx_std_26)
target_precompile_headers(agentic_cmake_pch_widgets PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/widgets_pch.h)
set_target_properties(agentic_cmake_pch_widgets PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF)
