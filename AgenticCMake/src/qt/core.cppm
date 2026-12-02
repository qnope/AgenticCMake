module;

#include <QAbstractItemModel>
#include <QAbstractTableModel>
#include <QChar>
#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QIODevice>
#include <QLineF>
#include <QMetaObject>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QRegularExpression>
#include <QSettings>
#include <QSizeF>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>

// The Qt Core names used by the project, exported so that its files import them.
export module agentic_cmake.qt.core;

export {
    using ::QAbstractItemModel;
    using ::QAbstractTableModel;
    using ::QChar;
    using ::QCoreApplication;
    using ::QEvent;
    using ::QFile;
    using ::QIODevice;
    using ::QIODeviceBase;
    using ::QLineF;
    using ::QMetaObject;
    using ::QModelIndex;
    using ::QObject;
    using ::QPoint;
    using ::QPointF;
    using ::QRect;
    using ::QRectF;
    using ::QRegularExpression;
    using ::QSettings;
    using ::QSizeF;
    using ::QSortFilterProxyModel;
    using ::QString;
    using ::QStringList;
    using ::QTemporaryDir;
    using ::QVariant;
    using ::qsizetype;
    using ::qreal;
    using ::qobject_cast;
    using ::quintptr;
    using ::operator|;
}

export namespace Qt {
using Qt::AlignmentFlag;
using Qt::AlignRight;
using Qt::CaseSensitivity;
using Qt::CaseInsensitive;
using Qt::ConnectionType;
using Qt::QueuedConnection;
using Qt::GlobalColor;
using Qt::black;
using Qt::white;
using Qt::AspectRatioMode;
using Qt::KeepAspectRatio;
using Qt::ItemDataRole;
using Qt::DisplayRole;
using Qt::DecorationRole;
using Qt::ToolTipRole;
using Qt::UserRole;
using Qt::Orientation;
using Qt::Horizontal;
using Qt::Vertical;
using Qt::WidgetAttribute;
using Qt::WA_DeleteOnClose;
}  // namespace Qt
