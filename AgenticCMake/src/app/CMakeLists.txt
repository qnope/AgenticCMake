# The application.
add_executable(AgenticCMake)
target_sources(AgenticCMake PRIVATE main.cpp)
target_link_libraries(AgenticCMake PRIVATE AgenticCMake::gui)
agentic_cmake_apply_options(AgenticCMake)
target_precompile_headers(AgenticCMake REUSE_FROM agentic_cmake_pch_widgets)
set_target_properties(AgenticCMake PROPERTIES MACOSX_BUNDLE ON)
