#pragma once

#include <filesystem>

#include <QColor>
#include <QString>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "ui_cmake_file_view.h"

namespace agentic_cmake::gui {

// The text of a file, or why it cannot be read.
struct FileText {
    QString text;
    QString error;
};

FileText read_cmake_file(const std::filesystem::path& path);

// The number of digits of the largest line number.
int line_number_digits(int line_count);

// A soft yellow, light on a light background and dark on a dark one, so it always
// stands out from the base color whatever the platform's highlight color is.
QColor line_highlight_color(const QColor& base);

// The read-only central view of a CMakeLists.txt, laid out in cmake_file_view.ui.
class CMakeFileView : public QWidget {
public:
    explicit CMakeFileView(QWidget* parent = nullptr);

    void load_file(const std::filesystem::path& path);

    // Scrolls to the 1-based `first` line and highlights every line from `first` to `last`;
    // a `first` line out of the file leaves the file at its top with no highlight.
    void show_lines(int first, int last);

private:
    Ui::CMakeFileView ui_;
    CMakeHighlighter* highlighter_ = nullptr;
    LineNumberGutter* gutter_ = nullptr;
};

}  // namespace agentic_cmake::gui
