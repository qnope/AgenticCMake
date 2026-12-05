// Real use of the public interface of call_format.h: prints each call, framed by markers.
#include "cmake/call_format.h"

#include <iostream>
#include <string>

using agentic_cmake::cmake::AddCallType;
using agentic_cmake::cmake::CallValues;
using agentic_cmake::cmake::add_call;
using agentic_cmake::cmake::target_call;

namespace {
void show(const std::string& label, const std::string& text)
{
    std::cout << "=== " << label << " ===\n" << text << "\n<<<END>>>\n";
}
}  // namespace

int main()
{
    show("A1 multi", target_call("target_link_libraries", "app", {{}, {"core"}, {"m", "n"}, {}}));
    show("A1 single", target_call("target_link_libraries", "app", {{}, {}, {"m"}, {}}));
    show("single no visibility", target_call("target_sources", "app", {{"main.cpp"}, {}, {}, {}}));
    show("single public", target_call("target_include_directories", "core", {{}, {"include"}, {}, {}}));
    show("all four order", target_call("target_compile_definitions", "app",
                                       {{"NV1", "NV2"}, {"P1"}, {"R1", "R2"}, {"I1"}}));
    show("interface only multi", target_call("target_include_directories", "hdr", {{}, {}, {}, {"a", "b"}}));
    show("empty", target_call("target_sources", "app", {}));
    show("quote space", target_call("target_compile_definitions", "app", {{}, {}, {"A=hello world"}, {}}));
    show("quote semicolon", target_call("target_compile_definitions", "app", {{}, {}, {"L=a;b"}, {}}));
    show("quote dq", target_call("target_compile_definitions", "app", {{}, {}, {"MSG=\"hi\""}, {}}));
    show("quote parens", target_call("target_compile_definitions", "app", {{}, {}, {"F(x)=x"}, {}}));
    show("quote backslash+space", target_call("target_compile_definitions", "app", {{}, {}, {"P=C:\\a b"}, {}}));
    show("backslash no quote", target_call("target_compile_definitions", "app", {{}, {}, {"P=C:\\ab"}, {}}));
    show("quoted multi", target_call("target_compile_definitions", "app",
                                     {{}, {"X=1 2"}, {"Y=\"q\"", "Z=a;b", "W=(w)"}, {}}));
    show("add exe", add_call(AddCallType::Executable, "app"));
    show("add static", add_call(AddCallType::StaticLibrary, "core"));
    show("add shared", add_call(AddCallType::SharedLibrary, "core"));
    show("add module", add_call(AddCallType::ModuleLibrary, "core"));
    show("add object", add_call(AddCallType::ObjectLibrary, "core"));
    show("add interface", add_call(AddCallType::InterfaceLibrary, "core"));
    return 0;
}
