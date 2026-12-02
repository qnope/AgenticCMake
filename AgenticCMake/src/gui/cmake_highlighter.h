#pragma once

#include <vector>

#include <QString>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// The kinds of CMake text the highlighter colors.
enum class CMakeToken { Command, Variable, String, Comment };

QTextCharFormat format_of(CMakeToken token);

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
    explicit CMakeHighlighter(QTextDocument* document);

protected:
    void highlightBlock(const QString& text) override;
};

}  // namespace agentic_cmake::gui
