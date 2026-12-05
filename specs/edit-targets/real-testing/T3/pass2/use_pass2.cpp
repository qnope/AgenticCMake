// Second pass: whole task T3, plus the earlier remarks (\, #, tab, newline).
#include "cmake/call_format.h"
#include <iostream>
using namespace agentic_cmake::cmake;
int main()
{
    std::cout << "# A1\n";
    std::cout << target_call("target_link_libraries", "app", {{}, {"core"}, {"m", "n"}, {}}) << "\n";
    std::cout << target_call("target_link_libraries", "app", {{}, {}, {"m"}, {}}) << "\n";
    std::cout << add_call(AddCallType::StaticLibrary, "core") << "\n";
    std::cout << "# B4 one value, no visibility\n";
    std::cout << target_call("target_sources", "app", {{"main.cpp"}, {}, {}, {}}) << "\n";
    std::cout << "# B4 order\n";
    std::cout << target_call("target_compile_definitions", "app", {{"Z0"}, {"P1", "P2"}, {"R1"}, {"I1", "I2"}}) << "\n";
    std::cout << target_call("target_compile_definitions", "app", {{}, {}, {}, {"I1"}}) << "\n";
    std::cout << "# B4 quoting\n";
    std::cout << target_call("target_compile_definitions", "q", {{}, {}, {"MSG=hello world", "L=a;b", "Q=say \"hi\"", "F=f(x)", "BS=C:\\dev\\inc", "H=A#B", "T=a\tb", "N=a\nb", "plain_value", "W=a\\b c"}, {}}) << "\n";
    std::cout << target_call("target_compile_definitions", "q1", {{}, {}, {"BS=C:\\dev"}, {}}) << "\n";
    std::cout << target_call("target_compile_definitions", "q2", {{}, {}, {"H=#x"}, {}}) << "\n";
    std::cout << "# B4 no value\n[" << target_call("target_link_libraries", "app", {}) << "]\n";
    std::cout << "# B5\n";
    std::cout << add_call(AddCallType::Executable, "app") << "\n";
    std::cout << add_call(AddCallType::StaticLibrary, "core") << "\n";
    std::cout << add_call(AddCallType::SharedLibrary, "core") << "\n";
    std::cout << add_call(AddCallType::ModuleLibrary, "core") << "\n";
    std::cout << add_call(AddCallType::ObjectLibrary, "core") << "\n";
    std::cout << add_call(AddCallType::InterfaceLibrary, "core") << "\n";
}
