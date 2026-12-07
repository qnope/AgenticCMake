#pragma once

// The colors of the CMake errors, warnings and deprecation warnings, in the Problems tab and in the Log tab.
#include <optional>
#include <string_view>
#include <vector>

#include <QStyledItemDelegate>
#include <QSyntaxHighlighter>

#include "cmake/cmake_messages.h"
#include "gui/fwd_decls.h"
#include "gui/palette.h"

namespace agentic_cmake::gui {

// The color of a severity in this theme: Error a red, Warning an orange, Deprecation a yellow-brown, readable
// on the window and the base colors of the theme.
Color severity_color(const Palette& palette, cmake::CMakeSeverity severity);

// The color of a cell of the problems model: the color of the severity of its row for the Severity and
// Message cells, none (the normal text color) for the other cells.
std::optional<Color> problem_cell_color(const Palette& palette, const QModelIndex& index);

// The severity of a line of a log, given the severity of the line before it: the severity of the message a
// "CMake Error", "CMake Warning" or "CMake Deprecation Warning" line starts, the severity of the line before
// for a blank, indented or call stack line inside a message, none for another line.
std::optional<cmake::CMakeSeverity> next_log_line_severity(std::optional<cmake::CMakeSeverity> previous,
                                                           std::string_view line);

// The severity of each line of a log text, none for a line outside any message.
std::vector<std::optional<cmake::CMakeSeverity>> log_line_severities(std::string_view text);

// Draws the Severity and Message cells of the Problems tab in the color of their severity.
class ProblemsDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void set_palette(const Palette& palette);

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

private:
    Palette palette_ = built_in_palettes().front();
};

// Draws the lines of the CMake messages of the Log tab in the color of their severity.
class LogHighlighter : public QSyntaxHighlighter {
public:
    explicit LogHighlighter(QTextDocument* document);

    void set_palette(const Palette& palette);

protected:
    void highlightBlock(const QString& text) override;

private:
    Palette palette_ = built_in_palettes().front();
};

}  // namespace agentic_cmake::gui
