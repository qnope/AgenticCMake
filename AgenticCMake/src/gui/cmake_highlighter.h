#pragma once

#include <vector>

#include <QString>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

#include "gui/fwd_decls.h"
#include "gui/palette.h"

namespace agentic_cmake::gui {

// The kinds of CMake text the highlighter colors.
enum class CMakeToken { Command, Variable, String, Comment };

// The color of the token in this palette.
Color syntax_color(const Palette& palette, CMakeToken token);

// The format of the token in this palette: its syntax color, bold commands, italic comments.
QTextCharFormat format_of(CMakeToken token, const Palette& palette);

// A run of `length` characters of a line, from `start`, that has one token kind.
struct TokenSpan {
    qsizetype start = 0;
    qsizetype length = 0;
    CMakeToken token = CMakeToken::Command;
};

// The tokens of one line of CMake, in the order they are applied: a later span overrides an earlier one.
std::vector<TokenSpan> cmake_tokens(const QString& text);

// Colors command names, ${...} references, quoted strings and # comments of CMake text.
class CMakeHighlighter : public QSyntaxHighlighter {
public:
    // Colors the document with the syntax colors of `palette`.
    CMakeHighlighter(QTextDocument* document, const Palette& palette);

    // Colors the whole document again with the syntax colors of `palette`.
    void set_palette(const Palette& palette);

protected:
    void highlightBlock(const QString& text) override;

private:
    Palette palette_;
};

}  // namespace agentic_cmake::gui
