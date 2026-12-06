# Reading and updating vcpkg.json: no Qt Gui or Widgets.
find_package(nlohmann_json CONFIG REQUIRED)

add_library(agentic_cmake_vcpkg STATIC)
add_library(AgenticCMake::vcpkg ALIAS agentic_cmake_vcpkg)
target_sources(agentic_cmake_vcpkg PRIVATE
    fwd_decls.h
    manifest_features.cpp
    manifest_features.h
    manifest_json.cpp
    manifest_json.h
    qt_ports.cpp
    qt_ports.h
    vcpkg_manifest.cpp
    vcpkg_manifest.h)
target_link_libraries(agentic_cmake_vcpkg
    PUBLIC AgenticCMake::pch_core
    PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(agentic_cmake_vcpkg PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_vcpkg)
target_precompile_headers(agentic_cmake_vcpkg REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_vcpkg PROPERTIES AUTOMOC OFF)
