#pragma once

#include <filesystem>

#include <QColor>
#include <QString>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "ui_cmake_file_view.h"

namespace agentic_cmake::gui {

// The text of a file shown under its name, or why it cannot be read.
struct FileText {
    QString name;
    QString text;
    QString error;

    bool operator==(const FileText&) const = default;
};

FileText read_cmake_file(const std::filesystem::path& path);

// The file `name` holding `text`, as read_cmake_file would read it, without reading the disk.
FileText cmake_file_text(const QString& name, const QString& text);

// The number of digits of the largest line number.
int line_number_digits(int line_count);

// The background of the highlighted lines in this palette: it stands out from the base color and keeps
// the text readable.
QColor line_highlight_color(const Palette& palette);

// The background of the line-number margin in this palette.
Color gutter_color(const Palette& palette);

// The color of the line numbers in this palette, readable on gutter_color().
Color line_number_color(const Palette& palette);

// The read-only central view of a CMakeLists.txt, laid out in cmake_file_view.ui.
class CMakeFileView : public QWidget {
public:
    explicit CMakeFileView(QWidget* parent = nullptr);

    void load_file(const std::filesystem::path& path);

    // Shows `text` under `name`, as load_file shows a file holding it.
    void load_text(const QString& name, const QString& text);

    // Scrolls to the 1-based `first` line and highlights every line from `first` to `last`;
    // a `first` line out of the file leaves the file at its top with no highlight.
    void show_lines(int first, int last);

    // The colors of the palette, applied at once to the syntax, the line numbers and the highlighted lines.
    void set_palette(const Palette& palette);

private:
    void highlight_lines(int first, int last);

    void show_file(const FileText& file);

    Ui::CMakeFileView ui_;
    CMakeHighlighter* highlighter_ = nullptr;
    LineNumberGutter* gutter_ = nullptr;
    QColor highlight_;
    // The 1-based highlighted lines; none while first_ is 0.
    int first_ = 0;
    int last_ = 0;
};

}  // namespace agentic_cmake::gui
