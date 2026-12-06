#include <gtest/gtest.h>

#include "cmake/alias_call.h"
#include "cmake/call_format.h"

namespace {

using agentic_cmake::cmake::AddCallType;
using agentic_cmake::cmake::alias_call;

}  // namespace

TEST(AliasCall, StaticLibraryGivesAddLibraryAlias) {
    EXPECT_EQ(alias_call("Demo::core", "core", AddCallType::StaticLibrary),
              "add_library(Demo::core ALIAS core)");
}

TEST(AliasCall, EveryOtherLibraryTypeGivesAddLibraryAlias) {
    for (const auto type : {AddCallType::SharedLibrary, AddCallType::ModuleLibrary,
                            AddCallType::ObjectLibrary, AddCallType::InterfaceLibrary}) {
        EXPECT_EQ(alias_call("ns::lib", "lib", type), "add_library(ns::lib ALIAS lib)");
    }
}

TEST(AliasCall, ExecutableGivesAddExecutableAlias) {
    EXPECT_EQ(alias_call("Demo::app", "app", AddCallType::Executable),
              "add_executable(Demo::app ALIAS app)");
}
