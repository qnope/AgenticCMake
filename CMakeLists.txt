cmake_minimum_required(VERSION 4.5)

project(AgenticCMake VERSION 0.1.0 LANGUAGES CXX)

include(cmake/msvc_cxx26.cmake)

option(AGENTIC_CMAKE_BUILD_TESTS "Build the Agentic CMake tests" ${PROJECT_IS_TOP_LEVEL})
option(AGENTIC_CMAKE_SANITIZERS "Build Agentic CMake with ASan + UBSan (ASan only with MSVC)" OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

add_subdirectory(AgenticCMake)

if(AGENTIC_CMAKE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

include(GNUInstallDirs)
install(TARGETS AgenticCMake
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .)
# Qt is a prebuilt shared install: copy its libraries and plugins into the package.
find_package(Qt6 REQUIRED COMPONENTS Core Widgets)
qt_generate_deploy_app_script(TARGET AgenticCMake
    OUTPUT_SCRIPT agentic_cmake_deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR)
install(SCRIPT ${agentic_cmake_deploy_script})

# One package per OS for the release workflow.
if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
set(CPACK_PACKAGE_NAME AgenticCMake)
include(CPack)
