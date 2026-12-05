#include "gui/cmake_file_view.h"

#include <algorithm>

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>

#include "gui/cmake_highlighter.h"
#include "gui/palette.h"

namespace agentic_cmake::gui {

namespace {

QString tr(const char* text) { return QCoreApplication::translate("CMakeFileView", text); }

QColor to_qcolor(Color color) { return QColor{color.red, color.green, color.blue}; }

}  // namespace

// Paints the line numbers of the editor in the left viewport margin.
class LineNumberGutter : public QWidget {
public:
    explicit LineNumberGutter(QPlainTextEdit* editor) : editor_{editor} {}

    int width_for_lines() const {
        return 8 + editor_->fontMetrics().horizontalAdvance(u'9') * line_number_digits(editor_->blockCount());
    }

    void set_colors(const Palette& palette) {
        background_ = to_qcolor(gutter_color(palette));
        text_ = to_qcolor(line_number_color(palette));
        update();
    }

    void update_geometry() {
        setFixedWidth(width_for_lines());
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter{this};
        painter.fillRect(rect(), background_);
        painter.setPen(text_);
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
    QColor background_;
    QColor text_;
};

namespace {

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

}  // namespace

FileText read_cmake_file(const std::filesystem::path& path) {
    QFile file{QString::fromStdString(path.string())};
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {.name = file.fileName(), .text = {}, .error = tr("Cannot open %1").arg(file.fileName())};
    }
    return {.name = file.fileName(), .text = QString::fromUtf8(file.readAll()), .error = {}};
}

FileText cmake_file_text(const QString& name, const QString& text) {
    // A file opened in text mode turns its "\r\n" line ends into "\n", and QFile
    // gives its name with '/' separators, also on Windows. QFile reads no disk here.
    return {.name = QFile{name}.fileName(), .text = QString{text}.replace(QStringLiteral("\r\n"), QStringLiteral("\n")), .error = {}};
}

int line_number_digits(int line_count) {
    return static_cast<int>(QString::number(std::max(1, line_count)).size());
}

QColor line_highlight_color(const Palette& palette) { return to_qcolor(palette.line_highlight); }

Color gutter_color(const Palette& palette) { return palette.window; }

Color line_number_color(const Palette& palette) { return palette.muted; }

CMakeFileView::CMakeFileView(QWidget* parent)
    : QWidget{parent}, highlight_{line_highlight_color(palette_by_id({}))} {
    const Palette palette = palette_by_id({});
    ui_.setupUi(this);
    auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setFixedPitch(true);
    ui_.text_edit->setFont(font);
    highlighter_ = new CMakeHighlighter{ui_.text_edit->document(), palette};
    gutter_ = new LineNumberGutter{ui_.text_edit};
    gutter_->set_colors(palette);
    ui_.editor_layout->insertWidget(0, gutter_);
    new GutterSync{ui_.text_edit, gutter_};
    gutter_->update_geometry();
}

void CMakeFileView::load_file(const std::filesystem::path& path) { show_file(read_cmake_file(path)); }

void CMakeFileView::load_text(const QString& name, const QString& text) { show_file(cmake_file_text(name, text)); }

void CMakeFileView::show_file(const FileText& file) {
    ui_.text_edit->setPlainText(file.text);
    ui_.error_label->setText(file.error);
    ui_.error_label->setVisible(!file.error.isEmpty());
    ui_.text_edit->setExtraSelections({});
    first_ = 0;
    gutter_->update_geometry();
}

void CMakeFileView::show_lines(int first, int last) {
    const QTextBlock first_block = ui_.text_edit->document()->findBlockByNumber(first - 1);
    if (!first_block.isValid()) {
        return;
    }
    ui_.text_edit->setTextCursor(QTextCursor{first_block});
    ui_.text_edit->centerCursor();
    highlight_lines(first, last);
}

void CMakeFileView::set_palette(const Palette& palette) {
    highlight_ = line_highlight_color(palette);
    highlighter_->set_palette(palette);
    gutter_->set_colors(palette);
    if (first_ > 0) {
        highlight_lines(first_, last_);
    }
}

void CMakeFileView::highlight_lines(int first, int last) {
    first_ = first;
    last_ = last;
    const QTextBlock first_block = ui_.text_edit->document()->findBlockByNumber(first - 1);
    QTextEdit::ExtraSelection line_selection;
    line_selection.format.setBackground(highlight_);
    line_selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    const int last_block_number = std::max(first, last) - 1;
    QList<QTextEdit::ExtraSelection> selections;
    for (QTextBlock block = first_block; block.isValid() && block.blockNumber() <= last_block_number;
         block = block.next()) {
        line_selection.cursor = QTextCursor{block};
        selections.append(line_selection);
    }
    ui_.text_edit->setExtraSelections(selections);
}

}  // namespace agentic_cmake::gui
