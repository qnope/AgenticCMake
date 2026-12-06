#include "gui/qt_modules_model.h"

#include "vcpkg/qt_ports.h"

namespace agentic_cmake::gui {

QtModulesModel::QtModulesModel(QObject* parent) : QAbstractListModel(parent) {
    for (auto& module : vcpkg::qt_modules()) {
        rows_.push_back({.module = std::move(module)});
    }
}

int QtModulesModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant QtModulesModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row& row = rows_[static_cast<std::size_t>(index.row())];
    if (role == Qt::DisplayRole) {
        return QString::fromStdString(row.module);
    }
    if (role == Qt::CheckStateRole) {
        return row.checked ? Qt::Checked : Qt::Unchecked;
    }
    return {};
}

Qt::ItemFlags QtModulesModel::flags(const QModelIndex& index) const {
    return QAbstractListModel::flags(index) | Qt::ItemIsUserCheckable;
}

bool QtModulesModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (role != Qt::CheckStateRole || !checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return false;
    }
    rows_[static_cast<std::size_t>(index.row())].checked = value.value<Qt::CheckState>() == Qt::Checked;
    emit dataChanged(index, index, {Qt::CheckStateRole});
    return true;
}

std::vector<std::string> QtModulesModel::checked() const {
    std::vector<std::string> modules;
    for (const Row& row : rows_) {
        if (row.checked) {
            modules.push_back(row.module);
        }
    }
    return modules;
}

}  // namespace agentic_cmake::gui
