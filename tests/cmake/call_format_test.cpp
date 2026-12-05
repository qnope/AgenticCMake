#include <string>

#include <gtest/gtest.h>

#include "cmake/call_format.h"

namespace {

using agentic_cmake::cmake::add_call;
using agentic_cmake::cmake::AddCallType;
using agentic_cmake::cmake::CallValues;
using agentic_cmake::cmake::target_call;

}  // namespace

TEST(CallFormat, SingleValueOnOneLine) {
    EXPECT_EQ(target_call("target_link_libraries", "app", CallValues{.private_values = {"m"}}),
              "target_link_libraries(app PRIVATE m)");
    EXPECT_EQ(target_call("target_sources", "app", CallValues{.interface_values = {"a.h"}}),
              "target_sources(app INTERFACE a.h)");
}

TEST(CallFormat, SingleValueWithoutVisibilityOnOneLine) {
    EXPECT_EQ(target_call("target_link_libraries", "app", CallValues{.no_visibility = {"core"}}),
              "target_link_libraries(app core)");
}

TEST(CallFormat, SeveralValuesOneKeywordAndValuePerLine) {
    EXPECT_EQ(target_call("target_link_libraries", "app",
                          CallValues{.public_values = {"core"}, .private_values = {"m", "n"}}),
              "target_link_libraries(app\n"
              "    PUBLIC\n"
              "        core\n"
              "    PRIVATE\n"
              "        m\n"
              "        n\n"
              ")");
}

TEST(CallFormat, SeveralValuesInVisibilityOrderKeepingValueOrder) {
    const CallValues values{.no_visibility = {"z", "y"},
                            .public_values = {"p2", "p1"},
                            .private_values = {"q"},
                            .interface_values = {"i2", "i1"}};
    EXPECT_EQ(target_call("target_compile_definitions", "core", values),
              "target_compile_definitions(core\n"
              "    z\n"
              "    y\n"
              "    PUBLIC\n"
              "        p2\n"
              "        p1\n"
              "    PRIVATE\n"
              "        q\n"
              "    INTERFACE\n"
              "        i2\n"
              "        i1\n"
              ")");
}

TEST(CallFormat, ValueWithSpecialCharacterIsQuoted) {
    const auto call = [](const std::string& value) {
        return target_call("target_compile_options", "app", CallValues{.private_values = {value}});
    };
    EXPECT_EQ(call("a b"), "target_compile_options(app PRIVATE \"a b\")");
    EXPECT_EQ(call("a;b"), "target_compile_options(app PRIVATE \"a;b\")");
    EXPECT_EQ(call("f(x)"), "target_compile_options(app PRIVATE \"f(x)\")");
    EXPECT_EQ(call("a)"), "target_compile_options(app PRIVATE \"a)\")");
    EXPECT_EQ(call("say \"hi\""), "target_compile_options(app PRIVATE \"say \\\"hi\\\"\")");
    EXPECT_EQ(call("C:\\a b"), "target_compile_options(app PRIVATE \"C:\\\\a b\")");
}

TEST(CallFormat, ValueWithBackslashIsQuotedAndEscaped) {
    EXPECT_EQ(target_call("target_include_directories", "app", CallValues{.private_values = {"C:\\dev\\include"}}),
              "target_include_directories(app PRIVATE \"C:\\\\dev\\\\include\")");
}

TEST(CallFormat, ValueWithHashIsQuoted) {
    EXPECT_EQ(target_call("target_compile_definitions", "app", CallValues{.private_values = {"A#B"}}),
              "target_compile_definitions(app PRIVATE \"A#B\")");
}

TEST(CallFormat, ValueWithAnyWhitespaceIsQuoted) {
    const auto call = [](const std::string& value) {
        return target_call("target_compile_options", "app", CallValues{.private_values = {value}});
    };
    EXPECT_EQ(call("a\tb"), "target_compile_options(app PRIVATE \"a\tb\")");
    EXPECT_EQ(call("a\nb"), "target_compile_options(app PRIVATE \"a\nb\")");
    EXPECT_EQ(call("a\rb"), "target_compile_options(app PRIVATE \"a\rb\")");
}

TEST(CallFormat, PlainValueIsNotQuoted) {
    EXPECT_EQ(target_call("target_compile_definitions", "app", CallValues{.private_values = {"A=1"}}),
              "target_compile_definitions(app PRIVATE A=1)");
}

TEST(CallFormat, NoValueGivesEmptyText) {
    EXPECT_EQ(target_call("target_link_libraries", "app", CallValues{}), "");
}

TEST(CallFormat, AddCallOfEachType) {
    EXPECT_EQ(add_call(AddCallType::Executable, "app"), "add_executable(app)");
    EXPECT_EQ(add_call(AddCallType::StaticLibrary, "core"), "add_library(core STATIC)");
    EXPECT_EQ(add_call(AddCallType::SharedLibrary, "core"), "add_library(core SHARED)");
    EXPECT_EQ(add_call(AddCallType::ModuleLibrary, "core"), "add_library(core MODULE)");
    EXPECT_EQ(add_call(AddCallType::ObjectLibrary, "core"), "add_library(core OBJECT)");
    EXPECT_EQ(add_call(AddCallType::InterfaceLibrary, "core"), "add_library(core INTERFACE)");
}
