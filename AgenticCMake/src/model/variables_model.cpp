#include "model/variables_model.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include <QStringList>

namespace agentic_cmake::model {

namespace {

QVariant text(const std::string& value) { return QString::fromStdString(value); }

QStringList string_list(const std::vector<std::string>& strings) {
    QStringList list;
    for (const auto& string : strings) {
        list.append(QString::fromStdString(string));
    }
    return list;
}

VariablesTable::Columns variables_columns() {
    return {{
        {"Name", [](const cmake::CacheEntry& entry) { return text(entry.name); }},
        {"Value", [](const cmake::CacheEntry& entry) { return text(entry.value); }},
        {"Type", [](const cmake::CacheEntry& entry) { return text(entry.type); }},
    }};
}

VariablesTable::Roles variables_roles() {
    return {{Qt::ToolTipRole, [](const cmake::CacheEntry& entry) { return text(entry.help); }},
            {VariablesModel::ChoicesRole,
             [](const cmake::CacheEntry& entry) { return QVariant(string_list(entry.strings)); }}};
}

bool is_bool(const cmake::CacheEntry& entry) { return entry.type == "BOOL"; }

bool is_editable(const cmake::CacheEntry& entry) { return entry.type != "INTERNAL"; }

// True for CMake: ON, TRUE, YES, Y or 1, in any case.
bool is_true(const std::string& value) {
    constexpr std::array<std::string_view, 5> TrueValues{"ON", "TRUE", "YES", "Y", "1"};
    std::string upper = value;
    std::ranges::transform(upper, upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return std::ranges::contains(TrueValues, upper);
}

QVariant check_state(const cmake::CacheEntry& entry) {
    return static_cast<int>(is_true(entry.value) ? Qt::Checked : Qt::Unchecked);
}

// The role through which the Value cell of the entry is set.
int edit_role(const cmake::CacheEntry& entry) { return is_bool(entry) ? Qt::CheckStateRole : Qt::EditRole; }

std::string new_value(const cmake::CacheEntry& entry, const QVariant& value) {
    if (is_bool(entry)) {
        return value.toInt() == Qt::Checked ? "ON" : "OFF";
    }
    return value.toString().toStdString();
}

}  // namespace

VariablesModel::VariablesModel(std::vector<cmake::CacheEntry> entries, QObject* parent)
    : VariablesTable(std::move(entries), variables_columns(), variables_roles(), parent) {
    remember_original_values();
    apply_filter();
}

void VariablesModel::set_entries(std::vector<cmake::CacheEntry> entries) {
    set_rows(std::move(entries));
    remember_original_values();
}

void VariablesModel::set_name_filter(const QString& filter) {
    name_filter_ = filter;
    apply_filter();
}

void VariablesModel::set_show_advanced(bool show) {
    show_advanced_ = show;
    apply_filter();
}

void VariablesModel::set_read_only(bool read_only) {
    read_only_ = read_only;
    notify_rows_changed(0, rowCount() - 1);
}

bool VariablesModel::is_read_only() const { return read_only_; }

Qt::ItemFlags VariablesModel::flags(const QModelIndex& index) const {
    auto flags = VariablesTable::flags(index);
    if (read_only_ || !index.isValid() || index.column() != ValueColumn || !is_editable(row(index.row()))) {
        return flags;
    }
    return flags | (is_bool(row(index.row())) ? Qt::ItemIsUserCheckable : Qt::ItemIsEditable);
}

QVariant VariablesModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return {};
    }
    const auto& entry = row(index.row());
    if (role == Qt::FontRole) {
        return is_changed(entry);
    }
    const bool value_cell = index.column() == ValueColumn;
    if (value_cell && role == Qt::CheckStateRole && is_bool(entry)) {
        return check_state(entry);
    }
    if (value_cell && role == Qt::EditRole && !is_bool(entry)) {
        return text(entry.value);
    }
    return VariablesTable::data(index, role);
}

bool VariablesModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (!flags(index).testAnyFlags(Qt::ItemIsEditable | Qt::ItemIsUserCheckable)
        || role != edit_role(row(index.row()))) {
        return false;
    }
    auto& entry = row_to_change(index.row());
    entry.value = new_value(entry, value);
    notify_rows_changed(index.row(), index.row());
    return true;
}

bool VariablesModel::has_changes() const {
    return std::ranges::any_of(rows(), [this](const cmake::CacheEntry& entry) { return is_changed(entry); });
}

std::vector<cmake::CacheEntry> VariablesModel::changes() const {
    std::vector<cmake::CacheEntry> changed;
    std::ranges::copy_if(rows(), std::back_inserter(changed),
                         [this](const cmake::CacheEntry& entry) { return is_changed(entry); });
    return changed;
}

void VariablesModel::discard_changes() {
    for (auto& entry : rows_to_change()) {
        entry.value = original_values_.at(entry.name);
    }
    notify_rows_changed(0, rowCount() - 1);
}

void VariablesModel::apply_filter() {
    set_filter([filter = name_filter_, show_advanced = show_advanced_](const cmake::CacheEntry& entry) {
        return (show_advanced || !entry.advanced)
            && QString::fromStdString(entry.name).contains(filter, Qt::CaseInsensitive);
    });
}

void VariablesModel::remember_original_values() {
    original_values_.clear();
    for (const auto& entry : rows()) {
        original_values_.emplace(entry.name, entry.value);
    }
}

bool VariablesModel::is_changed(const cmake::CacheEntry& entry) const {
    const auto original = original_values_.find(entry.name);
    return original != original_values_.end() && original->second != entry.value;
}

void VariablesModel::notify_rows_changed(int first, int last) {
    if (first <= last) {
        emit dataChanged(index(first, 0), index(last, columnCount() - 1));
    }
}

}  // namespace agentic_cmake::model
