#include "gui/cmake_highlighter.h"

#include <QColor>
#include <QFont>
#include <QRegularExpression>

namespace agentic_cmake::gui {

namespace {

// Quoted strings first; a # outside a string starts a comment up to the end of the line.
void add_strings_and_comment(const QString& text, std::vector<TokenSpan>& spans) {
    qsizetype string_start = -1;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (string_start >= 0) {
            if (c == u'\\') {
                ++i;
            } else if (c == u'"') {
                spans.push_back({string_start, i - string_start + 1, CMakeToken::String});
                string_start = -1;
            }
        } else if (c == u'"') {
            string_start = i;
        } else if (c == u'#') {
            spans.push_back({i, text.size() - i, CMakeToken::Comment});
            return;
        }
    }
    if (string_start >= 0) {
        spans.push_back({string_start, text.size() - string_start, CMakeToken::String});
    }
}

}  // namespace

Color syntax_color(const Palette& palette, CMakeToken token) {
    switch (token) {
    case CMakeToken::Command: return palette.syntax_command;
    case CMakeToken::Variable: return palette.syntax_variable;
    case CMakeToken::String: return palette.syntax_string;
    case CMakeToken::Comment: return palette.syntax_comment;
    }
    return palette.text;
}

QTextCharFormat format_of(CMakeToken token, const Palette& palette) {
    const Color color = syntax_color(palette, token);
    QTextCharFormat format;
    format.setForeground(QColor{color.red, color.green, color.blue});
    format.setFontWeight(token == CMakeToken::Command ? QFont::Bold : QFont::Normal);
    format.setFontItalic(token == CMakeToken::Comment);
    return format;
}

std::vector<TokenSpan> cmake_tokens(const QString& text) {
    std::vector<TokenSpan> spans;
    static const QRegularExpression command{R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*\()"};
    if (const auto match = command.match(text); match.hasMatch()) {
        spans.push_back({match.capturedStart(1), match.capturedLength(1), CMakeToken::Command});
    }
    static const QRegularExpression variable{R"(\$(ENV)?\{[^}]*\})"};
    for (auto it = variable.globalMatch(text); it.hasNext();) {
        const auto match = it.next();
        spans.push_back({match.capturedStart(), match.capturedLength(), CMakeToken::Variable});
    }
    add_strings_and_comment(text, spans);
    return spans;
}

CMakeHighlighter::CMakeHighlighter(QTextDocument* document, const Palette& palette)
    : QSyntaxHighlighter{document}, palette_{palette} {}

void CMakeHighlighter::set_palette(const Palette& palette) {
    palette_ = palette;
    rehighlight();
}

void CMakeHighlighter::highlightBlock(const QString& text) {
    for (const auto& span : cmake_tokens(text)) {
        setFormat(static_cast<int>(span.start), static_cast<int>(span.length), format_of(span.token, palette_));
    }
}

}  // namespace agentic_cmake::gui
