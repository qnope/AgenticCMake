# The application.
add_executable(AgenticCMake)
target_sources(AgenticCMake PRIVATE main.cpp)
target_link_libraries(AgenticCMake PRIVATE AgenticCMake::gui)
target_compile_features(AgenticCMake PRIVATE cxx_std_26)
target_precompile_headers(AgenticCMake REUSE_FROM agentic_cmake_pch_widgets)
set_target_properties(AgenticCMake PROPERTIES CXX_EXTENSIONS OFF MACOSX_BUNDLE ON)
