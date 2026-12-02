# The Qt Core wrapper module: the only place, with gui.cppm and widgets.cppm,
# that includes Qt headers. model/ and settings/ import it.
find_package(Qt6 REQUIRED COMPONENTS Core)
add_library(agentic_cmake_qt_core STATIC)
add_library(AgenticCMake::qt_core ALIAS agentic_cmake_qt_core)
target_link_libraries(agentic_cmake_qt_core PUBLIC Qt6::Core)
target_sources(agentic_cmake_qt_core
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/qt/core.cppm)
target_compile_features(agentic_cmake_qt_core PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_qt_core PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF)

# Every module of a src/ folder is picked up, so new tasks only add files.
file(GLOB agentic_cmake_model_modules CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/model/*.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cmake/*.cppm)

add_library(agentic_cmake_model STATIC)
add_library(AgenticCMake::model ALIAS agentic_cmake_model)
find_package(nlohmann_json CONFIG REQUIRED)
# model/ uses Qt Core only (item models), never Gui or Widgets.
target_link_libraries(agentic_cmake_model PUBLIC nlohmann_json::nlohmann_json AgenticCMake::qt_core)
target_sources(agentic_cmake_model
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${agentic_cmake_model_modules})
target_compile_features(agentic_cmake_model PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_model PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF)

# The user settings: Qt Core only, never Gui or Widgets.
file(GLOB agentic_cmake_settings_modules CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/settings/*.cppm)
add_library(agentic_cmake_settings STATIC)
add_library(AgenticCMake::settings ALIAS agentic_cmake_settings)
target_link_libraries(agentic_cmake_settings PUBLIC AgenticCMake::qt_core)
target_sources(agentic_cmake_settings
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${agentic_cmake_settings_modules})
target_compile_features(agentic_cmake_settings PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_settings PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF)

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
target_link_libraries(agentic_cmake_gui PUBLIC AgenticCMake::model AgenticCMake::settings Qt6::Widgets)
target_compile_features(agentic_cmake_gui PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_gui PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON AUTOMOC OFF AUTOUIC OFF)

# The application.
add_executable(AgenticCMake src/app/main.cpp)
target_link_libraries(AgenticCMake PRIVATE AgenticCMake::gui)
target_compile_features(AgenticCMake PRIVATE cxx_std_26)
set_target_properties(AgenticCMake PROPERTIES CXX_EXTENSIONS OFF CXX_MODULE_STD ON MACOSX_BUNDLE ON)
