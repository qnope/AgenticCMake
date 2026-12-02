# Every module of a src/ folder is picked up, so new tasks only add files.
file(GLOB agentic_cmake_model_modules CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/model/*.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cmake/*.cppm)

add_library(agentic_cmake_model STATIC)
add_library(AgenticCMake::model ALIAS agentic_cmake_model)
target_sources(agentic_cmake_model
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
        FILES ${agentic_cmake_model_modules})
target_compile_features(agentic_cmake_model PUBLIC cxx_std_26)
set_target_properties(agentic_cmake_model PROPERTIES CXX_EXTENSIONS OFF)
