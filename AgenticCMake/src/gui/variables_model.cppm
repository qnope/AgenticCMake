module;

#include <QAbstractTableModel>
#include <QCoreApplication>
#include <QString>
#include <QVariant>

#include <array>
#include <string>
#include <utility>
#include <vector>

export module agentic_cmake.gui.variables_model;

import agentic_cmake.cmake.cmake_cache;

export namespace agentic_cmake::gui {

// The read-only table of the cache entries: Name, Value, Type, with the help as tooltip.
// It shows the entries whose name contains the filter (ignoring case), and the
// advanced entries only when asked.
class VariablesModel : public QAbstractTableModel {
public:
    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr)
        : QAbstractTableModel(parent), entries_(std::move(entries)) {
        refresh();
    }

    void set_entries(std::vector<cmake::CacheEntry> entries) {
        entries_ = std::move(entries);
        reset_rows();
    }

    void set_filter(const QString& filter) {
        filter_ = filter;
        reset_rows();
    }

    void set_show_advanced(bool show) {
        show_advanced_ = show;
        reset_rows();
    }

    int rowCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() ? 0 : static_cast<int>(shown_.size());
    }

    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 3; }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid()) {
            return {};
        }
        const auto& entry = entries_[shown_[static_cast<std::size_t>(index.row())]];
        if (role == Qt::ToolTipRole) {
            return QString::fromStdString(entry.help);
        }
        if (role != Qt::DisplayRole) {
            return {};
        }
        const std::array columns{&entry.name, &entry.value, &entry.type};
        return QString::fromStdString(*columns[static_cast<std::size_t>(index.column())]);
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 || section > 2) {
            return {};
        }
        const std::array headers{"Name", "Value", "Type"};
        return QCoreApplication::translate("VariablesModel", headers[static_cast<std::size_t>(section)]);
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override {
        return index.isValid() ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags;
    }

private:
    bool is_shown(const cmake::CacheEntry& entry) const {
        return (show_advanced_ || !entry.advanced) &&
               QString::fromStdString(entry.name).contains(filter_, Qt::CaseInsensitive);
    }

    void refresh() {
        shown_.clear();
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (is_shown(entries_[i])) {
                shown_.push_back(i);
            }
        }
    }

    void reset_rows() {
        beginResetModel();
        refresh();
        endResetModel();
    }

    std::vector<cmake::CacheEntry> entries_;
    std::vector<std::size_t> shown_;
    QString filter_;
    bool show_advanced_ = false;
};

}  // namespace agentic_cmake::gui
