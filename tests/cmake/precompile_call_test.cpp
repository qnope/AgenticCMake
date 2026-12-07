#include <gtest/gtest.h>

#include "cmake/call_format.h"
#include "cmake/precompile_call.h"

namespace {

using agentic_cmake::cmake::CallValues;
using agentic_cmake::cmake::precompile_call;

}  // namespace

TEST(PrecompileCall, SingleHeaderOnOneLine) {
    EXPECT_EQ(precompile_call("app", CallValues{.private_values = {"<vector>"}}, ""),
              "target_precompile_headers(app PRIVATE <vector>)");
}

TEST(PrecompileCall, SeveralHeadersOneKeywordAndHeaderPerLine) {
    EXPECT_EQ(precompile_call("app", CallValues{.public_values = {"<vector>"}, .private_values = {"pch.h", "<map>"}},
                              ""),
              "target_precompile_headers(app\n"
              "    PUBLIC\n"
              "        <vector>\n"
              "    PRIVATE\n"
              "        pch.h\n"
              "        <map>\n"
              ")");
}

TEST(PrecompileCall, ReuseOnOneLine) {
    EXPECT_EQ(precompile_call("app", CallValues{}, "core"), "target_precompile_headers(app REUSE_FROM core)");
}

TEST(PrecompileCall, NoHeaderAndNoReuseGivesNoText) { EXPECT_EQ(precompile_call("app", CallValues{}, ""), ""); }
