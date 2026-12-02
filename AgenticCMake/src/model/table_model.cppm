module;

#include <QAbstractTableModel>
#include <QCoreApplication>
#include <QVariant>

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <utility>
#include <vector>

export module agentic_cmake.model.table_model;

export namespace agentic_cmake::model {

// A read-only table that owns its rows: they are moved in, never copied.
// Each column has a title (translated in the "TableModel" context) and a value
// accessor; extra roles (tooltip, ...) have one accessor for the whole row.
// A filter predicate hides the rows it rejects.
template <class Row, std::size_t ColumnCount>
class TableModel : public QAbstractTableModel {
public:
    using Accessor = std::function<QVariant(const Row&)>;
    using Predicate = std::function<bool(const Row&)>;

    struct Column {
        const char* title;
        Accessor value;
    };
    using Columns = std::array<Column, ColumnCount>;
    using Roles = std::map<int, Accessor>;

    TableModel(std::vector<Row> rows, Columns columns, Roles roles = {}, QObject* parent = nullptr)
        : QAbstractTableModel(parent), rows_(std::move(rows)), columns_(std::move(columns)), roles_(std::move(roles)) {
        refresh_visible();
    }

    void set_rows(std::vector<Row> rows) {
        beginResetModel();
        rows_ = std::move(rows);
        refresh_visible();
        endResetModel();
    }

    void set_filter(Predicate filter) {
        beginResetModel();
        filter_ = std::move(filter);
        refresh_visible();
        endResetModel();
    }

    const Row& row(int visible_row) const { return rows_[visible_[static_cast<std::size_t>(visible_row)]]; }

    int rowCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() ? 0 : static_cast<int>(visible_.size());
    }

    int columnCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() ? 0 : static_cast<int>(ColumnCount);
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid()) {
            return {};
        }
        const Row& shown = row(index.row());
        if (role == Qt::DisplayRole) {
            return columns_[static_cast<std::size_t>(index.column())].value(shown);
        }
        const auto accessor = roles_.find(role);
        return accessor == roles_.end() ? QVariant{} : accessor->second(shown);
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0
            || section >= static_cast<int>(ColumnCount)) {
            return {};
        }
        return QCoreApplication::translate("TableModel", columns_[static_cast<std::size_t>(section)].title);
    }

private:
    void refresh_visible() {
        visible_.clear();
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            if (!filter_ || filter_(rows_[i])) {
                visible_.push_back(i);
            }
        }
    }

    std::vector<Row> rows_;
    Columns columns_;
    Roles roles_;
    Predicate filter_;
    std::vector<std::size_t> visible_;
};

}  // namespace agentic_cmake::model
