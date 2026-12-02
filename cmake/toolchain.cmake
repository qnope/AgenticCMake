# Chain-loaded by vcpkg: on macOS, Apple Clang has no clang-scan-deps for C++
# modules, so use Homebrew LLVM when it is installed.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_CXX_COMPILER AND EXISTS /opt/homebrew/opt/llvm/bin/clang++)
    set(CMAKE_CXX_COMPILER /opt/homebrew/opt/llvm/bin/clang++)
endif()
# `import std;` needs the libc++ module sources; Homebrew LLVM ships them but its
# clang does not find them by itself.
if(CMAKE_CXX_COMPILER STREQUAL /opt/homebrew/opt/llvm/bin/clang++
   AND EXISTS /opt/homebrew/opt/llvm/lib/c++/libc++.modules.json)
    set(CMAKE_CXX_STDLIB_MODULES_JSON /opt/homebrew/opt/llvm/lib/c++/libc++.modules.json)
endif()
# Linux CI: the libc++.modules.json of the distribution has relative paths that
# do not resolve, so the setup action writes one with absolute paths.
if(DEFINED ENV{LIBCXX_MODULES_JSON})
    set(CMAKE_CXX_STDLIB_MODULES_JSON $ENV{LIBCXX_MODULES_JSON})
endif()
