module;

#include "ui_cmake_file_view.h"

#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QWidget>

export module agentic_cmake.gui.cmake_file_view;

import std;

import agentic_cmake.gui.cmake_highlighter;

namespace agentic_cmake::gui {

QString tr(const char* text) { return QCoreApplication::translate("CMakeFileView", text); }

}  // namespace agentic_cmake::gui

export namespace agentic_cmake::gui {

// The text of a file, or why it cannot be read.
struct FileText {
    QString text;
    QString error;
};

FileText read_cmake_file(const std::filesystem::path& path) {
    QFile file{QString::fromStdString(path.string())};
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {.text = {}, .error = tr("Cannot open %1").arg(file.fileName())};
    }
    return {.text = QString::fromUtf8(file.readAll()), .error = {}};
}

// The number of digits of the largest line number.
int line_number_digits(int line_count) {
    return static_cast<int>(QString::number(std::max(1, line_count)).size());
}

// A soft yellow, light on a light background and dark on a dark one, so it always
// stands out from the base color whatever the platform's highlight color is.
QColor line_highlight_color(const QColor& base) {
    return base.lightness() >= 128 ? QColor{255, 236, 140} : QColor{96, 84, 24};
}

}  // namespace agentic_cmake::gui

namespace agentic_cmake::gui {

// Paints the line numbers of the editor in the left viewport margin.
class LineNumberGutter : public QWidget {
public:
    explicit LineNumberGutter(QPlainTextEdit* editor) : editor_{editor} {}

    int width_for_lines() const {
        return 8 + editor_->fontMetrics().horizontalAdvance(u'9') * line_number_digits(editor_->blockCount());
    }

    void update_geometry() {
        setFixedWidth(width_for_lines());
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter{this};
        painter.fillRect(rect(), palette().alternateBase());
        painter.setPen(palette().color(QPalette::PlaceholderText));
        const QPoint offset = editor_->viewport()->mapToGlobal(QPoint{}) - mapToGlobal(QPoint{});
        for (QTextBlock block = editor_->document()->firstBlock(); block.isValid(); block = block.next()) {
            const QRect line = editor_->cursorRect(QTextCursor{block}).translated(offset);
            if (line.bottom() < 0 || line.top() > height()) {
                continue;
            }
            painter.drawText(0, line.top(), width() - 4, line.height(), Qt::AlignRight,
                             QString::number(block.blockNumber() + 1));
        }
    }

private:
    QPlainTextEdit* editor_;
};

// Keeps the gutter in sync with the editor: resize, scroll, new text.
class GutterSync : public QObject {
public:
    GutterSync(QPlainTextEdit* editor, LineNumberGutter* gutter) : QObject{editor}, gutter_{gutter} {
        editor->installEventFilter(this);
        editor->viewport()->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::Resize || event->type() == QEvent::Paint) {
            gutter_->update_geometry();
        }
        return false;
    }

private:
    LineNumberGutter* gutter_;
};

}  // namespace agentic_cmake::gui

export namespace agentic_cmake::gui {

// The read-only central view of a CMakeLists.txt, laid out in cmake_file_view.ui.
class CMakeFileView : public QWidget {
public:
    explicit CMakeFileView(QWidget* parent = nullptr) : QWidget{parent} {
        ui_.setupUi(this);
        auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        font.setFixedPitch(true);
        ui_.text_edit->setFont(font);
        highlighter_ = new CMakeHighlighter{ui_.text_edit->document()};
        gutter_ = new LineNumberGutter{ui_.text_edit};
        ui_.editor_layout->insertWidget(0, gutter_);
        new GutterSync{ui_.text_edit, gutter_};
        gutter_->update_geometry();
    }

    void load_file(const std::filesystem::path& path) {
        const auto file = read_cmake_file(path);
        ui_.text_edit->setPlainText(file.text);
        ui_.error_label->setText(file.error);
        ui_.error_label->setVisible(!file.error.isEmpty());
        ui_.text_edit->setExtraSelections({});
        gutter_->update_geometry();
    }

    // Scrolls to the 1-based `line` and highlights it.
    void show_line(int line) {
        const QTextBlock block = ui_.text_edit->document()->findBlockByNumber(line - 1);
        if (!block.isValid()) {
            return;
        }
        ui_.text_edit->setTextCursor(QTextCursor{block});
        ui_.text_edit->centerCursor();
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(line_highlight_color(ui_.text_edit->palette().color(QPalette::Base)));
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = QTextCursor{block};
        ui_.text_edit->setExtraSelections({selection});
    }

private:
    Ui::CMakeFileView ui_;
    CMakeHighlighter* highlighter_ = nullptr;
    LineNumberGutter* gutter_ = nullptr;
};

}  // namespace agentic_cmake::gui
