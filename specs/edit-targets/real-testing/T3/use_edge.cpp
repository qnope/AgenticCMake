// Edge values: backslash path, hash, tab, link without visibility then keyword.
#include "cmake/call_format.h"
#include <iostream>
using namespace agentic_cmake::cmake;
int main()
{
    std::cout << target_call("target_include_directories", "app", {{}, {}, {"C:\\dev\\include"}, {}}) << "\n";
    std::cout << target_call("target_compile_definitions", "app", {{}, {}, {"A#B"}, {}}) << "\n";
    std::cout << target_call("target_compile_definitions", "app", {{}, {}, {"T=a\tb"}, {}}) << "\n";
    std::cout << target_call("target_link_libraries", "app", {{"a"}, {}, {"b"}, {}}) << "\n";
    std::cout << target_call("target_link_libraries", "app2", {{"a", "b"}, {}, {}, {}}) << "\n";
}
