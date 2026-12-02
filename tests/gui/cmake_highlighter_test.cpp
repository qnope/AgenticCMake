#include <gtest/gtest.h>

#include <QString>
#include <QTextCharFormat>

import std;
import agentic_cmake.gui.cmake_highlighter;

using namespace agentic_cmake::gui;

namespace {

// The token of the character at `position`; a later span overrides an earlier one, as the highlighter applies them.
std::optional<CMakeToken> token_at(const std::vector<TokenSpan>& spans, qsizetype position) {
    std::optional<CMakeToken> token;
    for (const auto& span : spans) {
        if (position >= span.start && position < span.start + span.length) {
            token = span.token;
        }
    }
    return token;
}

bool has_token(const QString& line, qsizetype from, qsizetype length, CMakeToken token) {
    const auto spans = cmake_tokens(line);
    for (auto position = from; position < from + length; ++position) {
        if (token_at(spans, position) != token) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST(CMakeHighlighter, CommandNameIsACommand) {
    const QString line = "add_library(core STATIC a.cpp)";
    EXPECT_TRUE(has_token(line, 0, 11, CMakeToken::Command));
    EXPECT_FALSE(has_token(line, 12, 4, CMakeToken::Command));
}

TEST(CMakeHighlighter, VariableReferenceIsAVariable) {
    const QString line = "set(X ${FOO})";
    EXPECT_TRUE(has_token(line, 6, 6, CMakeToken::Variable));
    EXPECT_FALSE(has_token(line, 4, 1, CMakeToken::Variable));
}

TEST(CMakeHighlighter, QuotedStringIsAString) {
    EXPECT_TRUE(has_token("message(\"hello\")", 8, 7, CMakeToken::String));
}

TEST(CMakeHighlighter, CommentIsAComment) {
    EXPECT_TRUE(has_token("# comment", 0, 9, CMakeToken::Comment));
}

TEST(CMakeHighlighter, HashInsideStringIsNotComment) {
    const QString line = "message(\"a # b\")";
    EXPECT_TRUE(has_token(line, 8, 7, CMakeToken::String));
    EXPECT_FALSE(has_token(line, 11, 1, CMakeToken::Comment));
}

TEST(CMakeHighlighter, TheFourFormatsAreDifferent) {
    const CMakeToken tokens[] = {CMakeToken::Command, CMakeToken::Variable, CMakeToken::String,
                                 CMakeToken::Comment};
    for (auto a : tokens) {
        for (auto b : tokens) {
            if (a != b) {
                EXPECT_NE(format_of(a), format_of(b));
            }
        }
    }
}
