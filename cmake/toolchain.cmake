# Chain-loaded by vcpkg: on macOS, Apple Clang has no clang-scan-deps for C++
# modules, so use Homebrew LLVM when it is installed.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_CXX_COMPILER AND EXISTS /opt/homebrew/opt/llvm/bin/clang++)
    set(CMAKE_CXX_COMPILER /opt/homebrew/opt/llvm/bin/clang++)
endif()
