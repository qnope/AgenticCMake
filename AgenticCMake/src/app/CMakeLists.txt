# The application.
add_executable(AgenticCMake)
target_sources(AgenticCMake PRIVATE main.cpp)
target_link_libraries(AgenticCMake PRIVATE AgenticCMake::gui)
agentic_cmake_add_app_icon(AgenticCMake)
agentic_cmake_apply_options(AgenticCMake)
target_precompile_headers(AgenticCMake REUSE_FROM agentic_cmake_pch_widgets)
set_target_properties(AgenticCMake PROPERTIES MACOSX_BUNDLE ON)
# The installed app finds the Qt libraries that the Qt deploy script copies into the package: the
# build-tree RPATH to the Qt install is removed at install, and Qt links its libraries through @rpath.
include(GNUInstallDirs)
set_target_properties(AgenticCMake PROPERTIES
    INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@executable_path/../Frameworks,$ORIGIN/../${CMAKE_INSTALL_LIBDIR}>")
