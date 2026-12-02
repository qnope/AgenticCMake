#include <gtest/gtest.h>

#include "test_application.h"

#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include <optional>

import agentic_cmake.gui.cmake_highlighter;

using namespace agentic_cmake::gui;

namespace {

// The widgets need the shared QApplication before any test runs; created in main, after Qt registered its plugins.
struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

// The format the highlighter gave to the character at `position` of the first line.
std::optional<QTextCharFormat> format_at(const QTextDocument& document, int position) {
    for (const auto& range : document.firstBlock().layout()->formats()) {
        if (position >= range.start && position < range.start + range.length) {
            return range.format;
        }
    }
    return std::nullopt;
}

struct Highlighted {
    explicit Highlighted(const QString& text) : document{text}, highlighter{&document} {
        highlighter.rehighlight();
    }
    QTextDocument document;
    CMakeHighlighter highlighter;
};

bool has_format(const Highlighted& h, int from, int length, CMakeToken token) {
    for (int position = from; position < from + length; ++position) {
        const auto format = format_at(h.document, position);
        if (!format || *format != format_of(token)) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST(CMakeHighlighter, CommandNameHasCommandFormat) {
    const Highlighted h{"add_library(core STATIC a.cpp)"};
    EXPECT_TRUE(has_format(h, 0, 11, CMakeToken::Command));
    EXPECT_FALSE(has_format(h, 12, 4, CMakeToken::Command));
}

TEST(CMakeHighlighter, VariableReferenceHasVariableFormat) {
    const Highlighted h{"set(X ${FOO})"};
    EXPECT_TRUE(has_format(h, 6, 6, CMakeToken::Variable));
    EXPECT_FALSE(has_format(h, 4, 1, CMakeToken::Variable));
}

TEST(CMakeHighlighter, QuotedStringHasStringFormat) {
    const Highlighted h{"message(\"hello\")"};
    EXPECT_TRUE(has_format(h, 8, 7, CMakeToken::String));
}

TEST(CMakeHighlighter, CommentHasCommentFormat) {
    const Highlighted h{"# comment"};
    EXPECT_TRUE(has_format(h, 0, 9, CMakeToken::Comment));
}

TEST(CMakeHighlighter, HashInsideStringIsNotComment) {
    const Highlighted h{"message(\"a # b\")"};
    EXPECT_TRUE(has_format(h, 8, 7, CMakeToken::String));
    EXPECT_FALSE(has_format(h, 11, 1, CMakeToken::Comment));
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
