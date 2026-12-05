#include <gtest/gtest.h>

#include "gui/cmake_highlighter.h"
#include "gui/palette.h"

using namespace agentic_cmake::gui;

namespace {

constexpr CMakeToken AllTokens[] = {CMakeToken::Command, CMakeToken::Variable, CMakeToken::String,
                                    CMakeToken::Comment};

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

TEST(CMakeHighlighter, TheFourFormatsAreDifferentInEachPalette) {
    for (const auto& palette : built_in_palettes()) {
        for (auto a : AllTokens) {
            for (auto b : AllTokens) {
                if (a != b) {
                    EXPECT_NE(format_of(a, palette), format_of(b, palette)) << palette.id;
                }
            }
        }
    }
}

TEST(CMakeHighlighter, EveryTokenIsReadableOnTheBaseAndTheLineHighlightOfEachPalette) {
    for (const auto& palette : built_in_palettes()) {
        for (auto token : AllTokens) {
            const Color color = syntax_color(palette, token);
            EXPECT_GE(contrast_ratio(color, palette.base), 4.5) << palette.id << " token " << int(token);
            EXPECT_GE(contrast_ratio(color, palette.line_highlight), 4.5) << palette.id << " token " << int(token);
        }
    }
}

TEST(CMakeHighlighter, FormatHasTheSyntaxColorOfThePalette) {
    for (const auto& palette : built_in_palettes()) {
        for (auto token : AllTokens) {
            const Color color = syntax_color(palette, token);
            EXPECT_EQ(format_of(token, palette).foreground().color(), QColor(color.red, color.green, color.blue))
                << palette.id << " token " << int(token);
        }
    }
}

TEST(CMakeHighlighter, EachPaletteHasItsOwnSyntaxColors) {
    const auto palettes = built_in_palettes();
    for (auto token : AllTokens) {
        EXPECT_NE(syntax_color(palettes[0], token), syntax_color(palettes[1], token)) << int(token);
        EXPECT_NE(syntax_color(palettes[1], token), syntax_color(palettes[2], token)) << int(token);
    }
}
