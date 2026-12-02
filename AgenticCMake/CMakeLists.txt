# The precompiled header of the core folders (standard + Qt Core), built once
# and reused by cmake/, model/, settings/ and their tests.
find_package(Qt6 REQUIRED COMPONENTS Core)
add_library(agentic_cmake_pch_core STATIC src/pch/core_pch.cpp)
add_library(AgenticCMake::pch_core ALIAS agentic_cmake_pch_core)
target_link_libraries(agentic_cmake_pch_core PUBLIC Qt6::Core)
target_compile_features(agentic_cmake_pch_core PUBLIC cxx_std_26)
target_precompile_headers(agentic_cmake_pch_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/pch/core_pch.h)
set_target_properties(agentic_cmake_pch_core PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF)

# The Qt Core wrapper module, kept for the gui layer until it leaves the modules.
add_library(agentic_cmake_qt_core STATIC)
add_library(AgenticCMake::qt_core ALIAS agentic_cmake_qt_core)
target_link_libraries(agentic_cmake_qt_core PUBLIC Qt6::Core)
target_sources(agentic_cmake_qt_core
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/qt/core.cppm)
target_compile_features(agentic_cmake_qt_core PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_qt_core PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF)

# Every source of a src/ folder is picked up, so new tasks only add files.
file(GLOB agentic_cmake_model_sources CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/model/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cmake/*.cpp)

add_library(agentic_cmake_model STATIC ${agentic_cmake_model_sources})
add_library(AgenticCMake::model ALIAS agentic_cmake_model)
find_package(nlohmann_json CONFIG REQUIRED)
# model/ uses Qt Core only (item models), never Gui or Widgets.
target_link_libraries(agentic_cmake_model
    PUBLIC Qt6::Core AgenticCMake::pch_core
    PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(agentic_cmake_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(agentic_cmake_model PUBLIC cxx_std_26)
target_precompile_headers(agentic_cmake_model REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_model PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF)

# The user settings: Qt Core only, never Gui or Widgets.
file(GLOB agentic_cmake_settings_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/settings/*.cpp)
add_library(agentic_cmake_settings STATIC ${agentic_cmake_settings_sources})
add_library(AgenticCMake::settings ALIAS agentic_cmake_settings)
target_link_libraries(agentic_cmake_settings PUBLIC Qt6::Core AgenticCMake::pch_core)
target_include_directories(agentic_cmake_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(agentic_cmake_settings PUBLIC cxx_std_26)
target_precompile_headers(agentic_cmake_settings REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_settings PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF)

# The widgets of gui/, built on the Qt Designer files of ui/.
find_package(Qt6 REQUIRED COMPONENTS Widgets)

file(GLOB agentic_cmake_gui_modules CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/qt/gui.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/qt/widgets.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gui/*.cppm)
file(GLOB agentic_cmake_gui_forms CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.ui)
# AUTOUIC does not scan module units, so the forms are wrapped explicitly.
qt_wrap_ui(agentic_cmake_gui_form_headers ${agentic_cmake_gui_forms})
# The headers are made by their own target, built before any module scanning of
# the gui, including the BMIs a consumer with other flags synthesizes.
add_custom_target(agentic_cmake_gui_forms DEPENDS ${agentic_cmake_gui_form_headers})

add_library(agentic_cmake_gui STATIC)
add_library(AgenticCMake::gui ALIAS agentic_cmake_gui)
target_sources(agentic_cmake_gui
    PRIVATE ${agentic_cmake_gui_form_headers}
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${agentic_cmake_gui_modules})
target_include_directories(agentic_cmake_gui PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
add_dependencies(agentic_cmake_gui agentic_cmake_gui_forms)
target_link_libraries(agentic_cmake_gui PUBLIC AgenticCMake::model AgenticCMake::settings AgenticCMake::qt_core Qt6::Widgets)
target_compile_features(agentic_cmake_gui PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_gui PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF AUTOUIC OFF)

# The application.
add_executable(AgenticCMake src/app/main.cpp)
target_link_libraries(AgenticCMake PRIVATE AgenticCMake::gui)
target_compile_features(AgenticCMake PRIVATE cxx_std_26)
set_target_properties(AgenticCMake PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON MACOSX_BUNDLE ON)
