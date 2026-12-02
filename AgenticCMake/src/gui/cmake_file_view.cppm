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

#include <algorithm>
#include <filesystem>
#include <memory>

export module agentic_cmake.gui.cmake_file_view;

import agentic_cmake.gui.cmake_highlighter;

namespace agentic_cmake::gui {

// Paints the line numbers of the editor in the left viewport margin.
class LineNumberGutter : public QWidget {
public:
    explicit LineNumberGutter(QPlainTextEdit* editor) : editor_{editor} {}

    int width_for_lines() const {
        const int digits = static_cast<int>(QString::number(std::max(1, editor_->blockCount())).size());
        return 8 + editor_->fontMetrics().horizontalAdvance(u'9') * digits;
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

QString tr(const char* text) { return QCoreApplication::translate("CMakeFileView", text); }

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
        QFile file{QString::fromStdString(path.string())};
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            ui_.text_edit->clear();
            ui_.error_label->setText(tr("Cannot open %1").arg(file.fileName()));
            ui_.error_label->setVisible(true);
        } else {
            ui_.text_edit->setPlainText(QString::fromUtf8(file.readAll()));
            ui_.error_label->clear();
            ui_.error_label->setVisible(false);
        }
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
        selection.format.setBackground(line_highlight_color());
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = QTextCursor{block};
        ui_.text_edit->setExtraSelections({selection});
        highlighted_line_ = line;
    }

    // The background of the highlighted line, or an invalid color when no line is highlighted.
    QColor highlight_color() const {
        const auto selections = ui_.text_edit->extraSelections();
        return selections.isEmpty() ? QColor{} : selections.first().format.background().color();
    }

    QString text() const { return ui_.text_edit->toPlainText(); }
    bool is_read_only() const { return ui_.text_edit->isReadOnly(); }
    QFont text_font() const { return ui_.text_edit->font(); }
    int gutter_width() const { return gutter_->width_for_lines(); }
    int highlighted_line() const { return ui_.text_edit->extraSelections().isEmpty() ? 0 : highlighted_line_; }
    QString error_message() const { return ui_.error_label->text(); }

    // A soft yellow, light on a light background and dark on a dark one, so it always
    // stands out from the base color whatever the platform's highlight color is.
    QColor line_highlight_color() const {
        const bool light_base = ui_.text_edit->palette().color(QPalette::Base).lightness() >= 128;
        return light_base ? QColor{255, 236, 140} : QColor{96, 84, 24};
    }

    bool is_line_visible(int line) const {
        const QTextBlock block = ui_.text_edit->document()->findBlockByNumber(line - 1);
        if (!block.isValid()) {
            return false;
        }
        const QRect rect = ui_.text_edit->cursorRect(QTextCursor{block});
        return ui_.text_edit->viewport()->rect().contains(rect);
    }

private:
    Ui::CMakeFileView ui_;
    CMakeHighlighter* highlighter_ = nullptr;
    LineNumberGutter* gutter_ = nullptr;
    int highlighted_line_ = 0;
};

}  // namespace agentic_cmake::gui
