#pragma once

// The precompiled header of gui/, app/ (and, with GoogleTest, the gui tests):
// the standard headers, Qt Core, and the Qt Gui and Qt Widgets headers they use.
#include "pch/core_pch.h"

#include <cmath>
#include <compare>
#include <cstdint>
#include <ranges>
#include <span>
#include <thread>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileSystemModel>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHeaderView>
#include <QIdentityProxyModel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSyntaxHighlighter>
#include <QTableView>
#include <QTextCharFormat>
#include <QWidget>
