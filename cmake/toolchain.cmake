# Chain-loaded by vcpkg: on macOS, use Homebrew LLVM when it is installed, for
# its more complete C++26 support than Apple Clang.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_CXX_COMPILER AND EXISTS /opt/homebrew/opt/llvm/bin/clang++)
    set(CMAKE_CXX_COMPILER /opt/homebrew/opt/llvm/bin/clang++)
endif()
