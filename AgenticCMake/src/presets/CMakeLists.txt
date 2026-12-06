# Reading and rewriting CMakePresets.json: no Qt Gui or Widgets. The presets
# carry their fields as nlohmann JSON, so the users of this target see it too.
find_package(nlohmann_json CONFIG REQUIRED)

add_library(agentic_cmake_presets STATIC)
add_library(AgenticCMake::presets ALIAS agentic_cmake_presets)
target_sources(agentic_cmake_presets PRIVATE
    cache_variable_edit.cpp
    cache_variable_edit.h
    fwd_decls.h
    preset_condition.cpp
    preset_condition.h
    preset_edits.cpp
    preset_edits.h
    preset_inheritance.cpp
    preset_inheritance.h
    preset_macros.cpp
    preset_macros.h
    preset_references.cpp
    preset_references.h
    preset_run_command.cpp
    preset_run_command.h
    presets_file.cpp
    presets_file.h
    presets_version.cpp
    presets_version.h)
target_link_libraries(agentic_cmake_presets
    PUBLIC AgenticCMake::pch_core nlohmann_json::nlohmann_json)
target_include_directories(agentic_cmake_presets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_presets)
target_precompile_headers(agentic_cmake_presets REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_presets PROPERTIES AUTOMOC OFF)
