module;

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QGraphicsItem>
#include <QGraphicsLineItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QHeaderView>
#include <QIdentityProxyModel>
#include <QItemSelectionModel>
#include <QLayout>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTableView>
#include <QTextEdit>
#include <QToolButton>
#include <QWidget>

// The Qt Widgets names used by gui/, exported so that its files import them.
export module agentic_cmake.qt.widgets;

export import agentic_cmake.qt.gui;

export {
    using ::QAbstractItemView;
    using ::QAbstractScrollArea;
    using ::QApplication;
    using ::QCheckBox;
    using ::QComboBox;
    using ::QDialog;
    using ::QDialogButtonBox;
    using ::QDockWidget;
    using ::QFileDialog;
    using ::QGraphicsItem;
    using ::QGraphicsLineItem;
    using ::QGraphicsPolygonItem;
    using ::QGraphicsRectItem;
    using ::QGraphicsScene;
    using ::QGraphicsSimpleTextItem;
    using ::QGraphicsView;
    using ::QHeaderView;
    using ::QIdentityProxyModel;
    using ::QItemSelectionModel;
    using ::QLayout;
    using ::QLineEdit;
    using ::QMainWindow;
    using ::QMenu;
    using ::QMenuBar;
    using ::QMessageBox;
    using ::QPlainTextEdit;
    using ::QPushButton;
    using ::QScrollBar;
    using ::QSplitter;
    using ::QStatusBar;
    using ::QStyle;
    using ::QTableView;
    using ::QTextEdit;
    using ::QToolButton;
    using ::QWidget;
}
