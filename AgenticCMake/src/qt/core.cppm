module;

#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>

// The Qt Core names used by model/, exported so that its files import them.
export module agentic_cmake.qt.core;

export {
    using ::QAbstractItemModel;
    using ::QCoreApplication;
    using ::QModelIndex;
    using ::QObject;
    using ::QString;
    using ::QVariant;
    using ::quintptr;
}

export namespace Qt {
using Qt::ItemDataRole;
using Qt::DisplayRole;
using Qt::DecorationRole;
using Qt::ToolTipRole;
using Qt::UserRole;
}  // namespace Qt
