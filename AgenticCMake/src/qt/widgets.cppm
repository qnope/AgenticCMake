module;

#include <QApplication>
#include <QIcon>
#include <QIdentityProxyModel>
#include <QItemSelectionModel>
#include <QStyle>
#include <QWidget>

// The Qt Widgets names used by gui/, exported so that its files import them.
export module agentic_cmake.qt.widgets;

export import agentic_cmake.qt.core;

export {
    using ::QApplication;
    using ::QIcon;
    using ::QIdentityProxyModel;
    using ::QItemSelectionModel;
    using ::QStyle;
    using ::QWidget;
}
