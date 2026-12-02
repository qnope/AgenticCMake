module;

#include <QAction>
#include <QActionGroup>
#include <QBrush>
#include <QColor>
#include <QFileSystemModel>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPolygonF>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFormat>
#include <QWheelEvent>

// The Qt Gui names used by gui/, exported so that its files import them.
export module agentic_cmake.qt.gui;

export import agentic_cmake.qt.core;

export {
    using ::QAction;
    using ::QActionGroup;
    using ::QBrush;
    using ::QColor;
    using ::QFileSystemModel;
    using ::QFont;
    using ::QFontDatabase;
    using ::QIcon;
    using ::QPaintEvent;
    using ::QPainter;
    using ::QPalette;
    using ::QPen;
    using ::QPolygonF;
    using ::QResizeEvent;
    using ::QShowEvent;
    using ::QSyntaxHighlighter;
    using ::QTextBlock;
    using ::QTextCharFormat;
    using ::QTextCursor;
    using ::QTextDocument;
    using ::QTextFormat;
    using ::QWheelEvent;
}
