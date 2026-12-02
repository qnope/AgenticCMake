#include "model/variables_model.h"

#include <string>
#include <utility>

namespace agentic_cmake::model {

namespace {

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

}  // namespace

VariablesModel::VariablesModel(std::vector<cmake::CacheEntry> entries, QObject* parent)
    : VariablesTable(std::move(entries), variables_columns(), variables_roles(), parent) {
    apply_filter();
}

void VariablesModel::set_entries(std::vector<cmake::CacheEntry> entries) { set_rows(std::move(entries)); }

void VariablesModel::set_name_filter(const QString& filter) {
    name_filter_ = filter;
    apply_filter();
}

void VariablesModel::set_show_advanced(bool show) {
    show_advanced_ = show;
    apply_filter();
}

void VariablesModel::apply_filter() {
    set_filter([filter = name_filter_, show_advanced = show_advanced_](const cmake::CacheEntry& entry) {
        return (show_advanced || !entry.advanced)
            && QString::fromStdString(entry.name).contains(filter, Qt::CaseInsensitive);
    });
}

}  // namespace agentic_cmake::model
