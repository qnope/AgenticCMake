# The user settings: Qt Core only, never Gui or Widgets.
add_library(agentic_cmake_settings STATIC)
add_library(AgenticCMake::settings ALIAS agentic_cmake_settings)
target_sources(agentic_cmake_settings PRIVATE
    fwd_decls.h
    provider_config.cpp
    provider_config.h
    theme_setting.cpp
    theme_setting.h)
target_link_libraries(agentic_cmake_settings PUBLIC Qt6::Core AgenticCMake::pch_core)
target_include_directories(agentic_cmake_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_settings)
target_precompile_headers(agentic_cmake_settings REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_settings PROPERTIES AUTOMOC OFF)
