# The whole build configuration of the repo, in one INTERFACE target that every
# target links PRIVATE: the settings never reach a parent project's targets.

add_library(agentic_cmake_options INTERFACE)
add_library(AgenticCMake::options ALIAS agentic_cmake_options)

# C++26 (MSVC: /std:c++latest, see cmake/msvc_cxx26.cmake). CXX_EXTENSIONS is a
# property of each target and does not propagate, so GCC and Clang get -std=c++26
# here: it comes after the -std=gnu++26 of the compile feature and wins.
target_compile_features(agentic_cmake_options INTERFACE cxx_std_26)
set(agentic_cmake_gnu_like "$<CXX_COMPILER_ID:GNU,Clang,AppleClang>")
set(agentic_cmake_msvc "$<CXX_COMPILER_ID:MSVC>")
target_compile_options(agentic_cmake_options INTERFACE
    $<${agentic_cmake_gnu_like}:-std=c++26>)

# Warnings as errors. Third-party headers (Qt, vcpkg, GoogleTest) come from
# imported targets, so they are SYSTEM includes and their warnings are ignored.
target_compile_options(agentic_cmake_options INTERFACE
    $<${agentic_cmake_gnu_like}:-Wall -Wextra -Wpedantic -Werror>
    $<${agentic_cmake_msvc}:/W4 /WX /external:anglebrackets /external:W0>)

if(AGENTIC_CMAKE_SANITIZERS)
    set(agentic_cmake_sanitize_flags -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    target_compile_options(agentic_cmake_options INTERFACE
        $<${agentic_cmake_gnu_like}:${agentic_cmake_sanitize_flags}>
        $<${agentic_cmake_msvc}:/fsanitize=address>)
    target_link_options(agentic_cmake_options INTERFACE
        $<${agentic_cmake_gnu_like}:${agentic_cmake_sanitize_flags}>)
endif()

# Applies the options to a target: links them PRIVATE, turns off the scan for
# C++ modules and, with the sanitizers, drops the MSVC runtime checks (/RTC1),
# which /fsanitize=address does not allow. These are target properties: they
# cannot come through the INTERFACE target, hence this function.
# The repo uses no C++ modules. With C++20 and later, CMake scans every source
# for modules and adds -fmodules-ts to it with GCC, but not to the precompiled
# header: GCC then rejects the precompiled header (silently) and parses it again
# as text in every source.
function(agentic_cmake_apply_options target)
    target_link_libraries(${target} PRIVATE AgenticCMake::options)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES OFF)
    if(AGENTIC_CMAKE_SANITIZERS)
        set_target_properties(${target} PROPERTIES MSVC_RUNTIME_CHECKS "")
    endif()
endfunction()
