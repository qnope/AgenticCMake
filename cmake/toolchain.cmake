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
# apt.llvm.org (Linux): clang++-N finds a libc++.modules.json whose relative paths
# do not resolve; use the one of /usr/lib/llvm-N.
if(CMAKE_HOST_LINUX AND "$ENV{CXX}" MATCHES "clang\\+\\+-([0-9]+)$"
   AND EXISTS /usr/lib/llvm-${CMAKE_MATCH_1}/lib/libc++.modules.json)
    set(CMAKE_CXX_STDLIB_MODULES_JSON /usr/lib/llvm-${CMAKE_MATCH_1}/lib/libc++.modules.json)
endif()
