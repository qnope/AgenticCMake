#include <gtest/gtest.h>

#include "cmake/variable_expansion.h"

namespace {

using agentic_cmake::cmake::expand_variables;
using agentic_cmake::cmake::Variables;

const Variables Table{{"A", "x"}, {"B", "1"}, {"A_1", "y"}};

}  // namespace

TEST(VariableExpansion, ReferenceIsReplacedByItsValue) {
    EXPECT_EQ(expand_variables("${A}", Table), "x");
}

TEST(VariableExpansion, TextWithoutReferenceIsUnchanged) {
    EXPECT_EQ(expand_variables("src/main.cpp", Table), "src/main.cpp");
}

TEST(VariableExpansion, SeveralReferencesAreAllReplaced) {
    EXPECT_EQ(expand_variables("${A}-${B}", Table), "x-1");
}

TEST(VariableExpansion, NestedReferenceIsExpandedFromTheInside) {
    EXPECT_EQ(expand_variables("${A_${B}}", Table), "y");
}

TEST(VariableExpansion, MissingVariableGivesEmptyString) {
    EXPECT_EQ(expand_variables("<${MISSING}>", Table), "<>");
}

TEST(VariableExpansion, DollarThatStartsNoReferenceIsKept) {
    EXPECT_EQ(expand_variables("$x", Table), "$x");
    EXPECT_EQ(expand_variables("cost: 5$", Table), "cost: 5$");
}

TEST(VariableExpansion, AcceptanceMixedText) {
    EXPECT_EQ(expand_variables("${A}/${A_${B}}/${MISSING}!", Table), "x/y/!");
}
