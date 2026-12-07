# Loads a project: runs cmake, reads its File API reply into the model.
find_package(nlohmann_json CONFIG REQUIRED)
add_library(agentic_cmake_loader STATIC)
add_library(AgenticCMake::loader ALIAS agentic_cmake_loader)
target_sources(agentic_cmake_loader PRIVATE
    cmake_project_source.cpp
    cmake_project_source.h
    declared_settings.cpp
    declared_settings.h
    external_dependencies.cpp
    external_dependencies.h
    file_api_definition.cpp
    file_api_definition.h
    file_api_reply.cpp
    file_api_reply.h
    file_api_settings.cpp
    file_api_settings.h
    file_fetcher.cpp
    file_fetcher.h
    fwd_decls.h
    project_loader.cpp
    project_loader.h
    presets_loader.cpp
    presets_loader.h
    project_source.h
    remote_url.cpp
    remote_url.h
    static_commands.cpp
    static_commands.h
    static_conditions.cpp
    static_conditions.h
    static_fallback_source.cpp
    static_fallback_source.h
    static_options.cpp
    static_options.h
    static_qt_auto.cpp
    static_qt_auto.h
    static_qt_commands.cpp
    static_qt_commands.h
    static_reader.cpp
    static_reader.h
    static_scopes.cpp
    static_scopes.h
    static_target_settings.cpp
    static_target_settings.h
    static_targets.cpp
    static_targets.h
    static_variables.cpp
    static_variables.h
    target_entries.cpp
    target_entries.h)
target_link_libraries(agentic_cmake_loader
    PUBLIC AgenticCMake::cmake AgenticCMake::model AgenticCMake::pch_core AgenticCMake::presets
    PRIVATE Qt6::Network nlohmann_json::nlohmann_json)
target_include_directories(agentic_cmake_loader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_loader)
target_precompile_headers(agentic_cmake_loader REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_loader PROPERTIES AUTOMOC OFF)
