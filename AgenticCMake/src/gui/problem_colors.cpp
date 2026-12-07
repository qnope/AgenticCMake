#include "gui/problem_colors.h"

#include <algorithm>
#include <array>

#include <QColor>
#include <QModelIndex>
#include <QPalette>
#include <QStyleOptionViewItem>
#include <QTextCharFormat>

#include "model/cmake_problems_model.h"

namespace agentic_cmake::gui {

namespace {

using cmake::CMakeSeverity;

struct SeverityColors {
    std::string_view palette_id;
    Color error;
    Color warning;
    Color deprecation;
};

// A contrast of at least 4.5 with the window and the base colors of their palette.
constexpr std::array ThemeSeverityColors{
    SeverityColors{"dark", hex(0xff6b68), hex(0xf0a050), hex(0xd4b860)},
    SeverityColors{"light", hex(0xc42b2b), hex(0xa84f00), hex(0x7d6400)},
    SeverityColors{"high-contrast", hex(0xff6e6e), hex(0xffa040), hex(0xe8cc60)},
};

constexpr int SeverityColumn = 0;
constexpr int MessageColumn = 3;
constexpr std::string_view CallStackHeader = "Call Stack (most recent call first):";
// The block state of a line outside any message, as QSyntaxHighlighter gives for the first block.
constexpr int NoSeverityState = -1;

QColor to_qcolor(Color color) { return QColor(color.red, color.green, color.blue); }

bool continues_message(std::string_view line) {
    return line.find_first_not_of(" \t\r") == std::string_view::npos || line.starts_with(' ') ||
           line.starts_with('\t') || line.starts_with(CallStackHeader);
}

}  // namespace

Color severity_color(const Palette& palette, CMakeSeverity severity) {
    const auto found = std::ranges::find(ThemeSeverityColors, palette.id, &SeverityColors::palette_id);
    const SeverityColors& colors = found == ThemeSeverityColors.end() ? ThemeSeverityColors.front() : *found;
    switch (severity) {
    case CMakeSeverity::Warning: return colors.warning;
    case CMakeSeverity::Deprecation: return colors.deprecation;
    case CMakeSeverity::Error: break;
    }
    return colors.error;
}

std::optional<Color> problem_cell_color(const Palette& palette, const QModelIndex& index) {
    if (index.column() != SeverityColumn && index.column() != MessageColumn) {
        return std::nullopt;
    }
    const QVariant severity = index.data(model::CMakeProblemsModel::SeverityRole);
    if (!severity.isValid()) {
        return std::nullopt;
    }
    return severity_color(palette, static_cast<CMakeSeverity>(severity.toInt()));
}

std::optional<CMakeSeverity> next_log_line_severity(std::optional<CMakeSeverity> previous, std::string_view line) {
    if (const auto messages = cmake::parse_cmake_messages(line); !messages.empty()) {
        return messages.front().severity;
    }
    return previous && continues_message(line) ? previous : std::nullopt;
}

std::vector<std::optional<CMakeSeverity>> log_line_severities(std::string_view text) {
    std::vector<std::optional<CMakeSeverity>> severities;
    std::optional<CMakeSeverity> previous;
    while (!text.empty()) {
        const auto end = text.find('\n');
        previous = next_log_line_severity(previous, text.substr(0, end));
        severities.push_back(previous);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    return severities;
}

void ProblemsDelegate::set_palette(const Palette& palette) { palette_ = palette; }

void ProblemsDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    if (const auto color = problem_cell_color(palette_, index)) {
        option->palette.setColor(QPalette::Text, to_qcolor(*color));
    }
}

LogHighlighter::LogHighlighter(QTextDocument* document) : QSyntaxHighlighter(document) {}

void LogHighlighter::set_palette(const Palette& palette) {
    palette_ = palette;
    rehighlight();
}

void LogHighlighter::highlightBlock(const QString& text) {
    const int state = previousBlockState();
    const auto previous = state == NoSeverityState ? std::nullopt : std::optional(static_cast<CMakeSeverity>(state));
    const auto severity = next_log_line_severity(previous, text.toStdString());
    setCurrentBlockState(severity ? static_cast<int>(*severity) : NoSeverityState);
    if (severity) {
        QTextCharFormat format;
        format.setForeground(to_qcolor(severity_color(palette_, *severity)));
        setFormat(0, static_cast<int>(text.size()), format);
    }
}

}  // namespace agentic_cmake::gui
