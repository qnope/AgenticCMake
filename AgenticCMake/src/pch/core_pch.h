#pragma once

// The precompiled header of cmake/, model/, settings/ (and, with GoogleTest, their tests):
// the standard headers and the Qt Core headers they use. No Qt Widgets here.
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractTableModel>
#include <QCoreApplication>
#include <QModelIndex>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QVariant>
