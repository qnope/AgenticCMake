# The logo of Agentic CMake, drawn in agentic_cmake.svg (agentic_cmake_small.svg
# for 16 to 32 px), rendered to one PNG per size, to the Windows .ico and to the
# macOS .icns. The functions below give it to the targets that ask for it.

# Adds the PNG files to <target> as Qt resources, under :/logo/, for the window icon.
function(agentic_cmake_add_logo_resources target)
    set(logo_dir ${CMAKE_CURRENT_FUNCTION_LIST_DIR})
    qt_add_resources(${target} agentic_cmake_logo
        PREFIX /logo
        BASE ${logo_dir}
        FILES
            ${logo_dir}/agentic_cmake_16.png
            ${logo_dir}/agentic_cmake_24.png
            ${logo_dir}/agentic_cmake_32.png
            ${logo_dir}/agentic_cmake_48.png
            ${logo_dir}/agentic_cmake_64.png
            ${logo_dir}/agentic_cmake_128.png
            ${logo_dir}/agentic_cmake_256.png
            ${logo_dir}/agentic_cmake_512.png)
endfunction()

# Gives the executable <target> the logo as its platform icon: the icon of the
# .exe on Windows, the icon of the bundle on macOS.
function(agentic_cmake_add_app_icon target)
    set(logo_dir ${CMAKE_CURRENT_FUNCTION_LIST_DIR})
    if(WIN32)
        target_sources(${target} PRIVATE ${logo_dir}/agentic_cmake.rc)
        # The resource compiler finds agentic_cmake.ico, named by the .rc, here.
        target_include_directories(${target} PRIVATE $<$<COMPILE_LANGUAGE:RC>:${logo_dir}>)
    elseif(APPLE)
        target_sources(${target} PRIVATE ${logo_dir}/agentic_cmake.icns)
        set_source_files_properties(${logo_dir}/agentic_cmake.icns
            PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_target_properties(${target} PROPERTIES MACOSX_BUNDLE_ICON_FILE agentic_cmake.icns)
    endif()
endfunction()
