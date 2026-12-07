# The CMake language and the cmake tool: Qt Core only, no model, no loader.
add_library(agentic_cmake_cmake STATIC)
add_library(AgenticCMake::cmake ALIAS agentic_cmake_cmake)
target_sources(agentic_cmake_cmake PRIVATE
    block_condition.cpp
    block_condition.h
    alias_call.cpp
    alias_call.h
    build_folder.cpp
    build_folder.h
    call_extent.cpp
    call_extent.h
    call_format.cpp
    call_format.h
    call_lines.cpp
    call_lines.h
    clean_build_folder.cpp
    clean_build_folder.h
    command_parser.cpp
    command_parser.h
    condition.cpp
    condition.h
    condition_blocks.cpp
    condition_blocks.h
    cmake_cache.cpp
    cmake_cache.h
    cmake_messages.cpp
    cmake_messages.h
    configure_command.cpp
    configure_command.h
    configure_runner.cpp
    configure_runner.h
    configure_runner_windows.cpp
    configure_runner_windows.h
    file_api_query.cpp
    file_api_query.h
    find_package_edit.cpp
    find_package_edit.h
    kept_lines.cpp
    kept_lines.h
    option_edit.cpp
    option_edit.h
    precompile_call.cpp
    precompile_call.h
    subdirectory_condition.cpp
    subdirectory_condition.h
    find_package_components.cpp
    find_package_components.h
    fwd_decls.h
    qt_auto_edit.cpp
    qt_auto_edit.h
    target_rewrite.cpp
    target_rewrite.h
    variable_expansion.cpp
    variable_expansion.h)
target_link_libraries(agentic_cmake_cmake PUBLIC Qt6::Core AgenticCMake::pch_core)
target_include_directories(agentic_cmake_cmake PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_cmake)
target_precompile_headers(agentic_cmake_cmake REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_cmake PROPERTIES AUTOMOC OFF)
