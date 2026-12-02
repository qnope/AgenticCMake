module;

#include <QString>
#include <QVariant>

#include <string>
#include <utility>
#include <vector>

export module agentic_cmake.model.variables_model;

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.model.table_model;

namespace agentic_cmake::model {

using VariablesTable = TableModel<cmake::CacheEntry, 3>;

QVariant text(const std::string& value) { return QString::fromStdString(value); }

VariablesTable::Columns variables_columns() {
    return {{
        {"Name", [](const cmake::CacheEntry& entry) { return text(entry.name); }},
        {"Value", [](const cmake::CacheEntry& entry) { return text(entry.value); }},
        {"Type", [](const cmake::CacheEntry& entry) { return text(entry.type); }},
    }};
}

VariablesTable::Roles variables_roles() {
    return {{Qt::ToolTipRole, [](const cmake::CacheEntry& entry) { return text(entry.help); }}};
}

}  // namespace agentic_cmake::model

export namespace agentic_cmake::model {

// The read-only table of the cache entries: Name, Value, Type, with the help as tooltip.
// It shows the entries whose name contains the name filter (ignoring case), and the
// advanced entries only when asked.
class VariablesModel : public VariablesTable {
public:
    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr)
        : VariablesTable(std::move(entries), variables_columns(), variables_roles(), parent) {
        apply_filter();
    }

    void set_entries(std::vector<cmake::CacheEntry> entries) { set_rows(std::move(entries)); }

    void set_name_filter(const QString& filter) {
        name_filter_ = filter;
        apply_filter();
    }

    void set_show_advanced(bool show) {
        show_advanced_ = show;
        apply_filter();
    }

private:
    void apply_filter() {
        set_filter([filter = name_filter_, show_advanced = show_advanced_](const cmake::CacheEntry& entry) {
            return (show_advanced || !entry.advanced)
                && QString::fromStdString(entry.name).contains(filter, Qt::CaseInsensitive);
        });
    }

    QString name_filter_;
    bool show_advanced_ = false;
};

}  // namespace agentic_cmake::model
