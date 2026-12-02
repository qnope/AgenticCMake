module;

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QRegularExpression>
#include <QString>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QTextDocument>

export module agentic_cmake.gui.cmake_highlighter;

export namespace agentic_cmake::gui {

// The kinds of CMake text the highlighter colors.
enum class CMakeToken { Command, Variable, String, Comment };

QTextCharFormat format_of(CMakeToken token) {
    QTextCharFormat format;
    switch (token) {
    case CMakeToken::Command:
        format.setForeground(QColor{0x1f, 0x4f, 0xb0});
        format.setFontWeight(QFont::Bold);
        break;
    case CMakeToken::Variable: format.setForeground(QColor{0x8a, 0x3f, 0xa8}); break;
    case CMakeToken::String: format.setForeground(QColor{0x2e, 0x7d, 0x32}); break;
    case CMakeToken::Comment:
        format.setForeground(QColor{0x80, 0x80, 0x80});
        format.setFontItalic(true);
        break;
    }
    return format;
}

// Colors command names, ${...} references, quoted strings and # comments of CMake text.
class CMakeHighlighter : public QSyntaxHighlighter {
public:
    explicit CMakeHighlighter(QTextDocument* document) : QSyntaxHighlighter{document} {}

protected:
    void highlightBlock(const QString& text) override {
        static const QRegularExpression command{R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*\()"};
        if (const auto match = command.match(text); match.hasMatch()) {
            setFormat(match.capturedStart(1), match.capturedLength(1), format_of(CMakeToken::Command));
        }
        static const QRegularExpression variable{R"(\$(ENV)?\{[^}]*\})"};
        for (auto it = variable.globalMatch(text); it.hasNext();) {
            const auto match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), format_of(CMakeToken::Variable));
        }
        highlight_strings_and_comment(text);
    }

private:
    // Quoted strings first; a # outside a string starts a comment up to the end of the line.
    void highlight_strings_and_comment(const QString& text) {
        qsizetype string_start = -1;
        for (qsizetype i = 0; i < text.size(); ++i) {
            const QChar c = text[i];
            if (string_start >= 0) {
                if (c == u'\\') {
                    ++i;
                } else if (c == u'"') {
                    setFormat(string_start, i - string_start + 1, format_of(CMakeToken::String));
                    string_start = -1;
                }
            } else if (c == u'"') {
                string_start = i;
            } else if (c == u'#') {
                setFormat(i, text.size() - i, format_of(CMakeToken::Comment));
                return;
            }
        }
        if (string_start >= 0) {
            setFormat(string_start, text.size() - string_start, format_of(CMakeToken::String));
        }
    }
};

}  // namespace agentic_cmake::gui
