#include "model/variables_model.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include <QStringList>

#include "model/variable_commands.h"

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
    carry_pending_changes();
}

void VariablesModel::set_command_stack(CommandStack& stack) { stack_ = &stack; }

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
    notify_all_rows_changed();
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
    const auto& entry = row(index.row());
    if (auto changed = new_value(entry, value); changed != entry.value) {
        stack_->push(std::make_unique<SetVariableCommand>(*this, entry.name, entry.value, std::move(changed)));
    }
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
    notify_all_rows_changed();
}

void VariablesModel::cancel() {
    while (pending_edits_ > 0 && stack_->can_undo()) {
        stack_->undo();
    }
}

void VariablesModel::configure(ConfigureFunction run) {
    auto changed = changes();
    if (changed.empty()) {
        return;
    }
    auto before = changed;
    for (auto& entry : before) {
        entry.value = original_values_.at(entry.name);
    }
    stack_->push(std::make_unique<ConfigureVariablesCommand>(*this, std::move(changed), std::move(before), std::move(run)));
}

void VariablesModel::apply_edit(const std::string& name, const std::string& value, bool done) {
    pending_edits_ += done ? 1 : -1;
    set_value(name, value);
    if (!carried_changes_.empty()) {
        carried_changes_ = changes();  // the reload still to come keeps the edits made since
    }
}

int VariablesModel::forget_pending_edits() {
    carried_changes_.clear();
    return std::exchange(pending_edits_, 0);
}

void VariablesModel::restore_pending(const std::vector<cmake::CacheEntry>& changes,
                                     const std::vector<cmake::CacheEntry>& before, int pending_edits) {
    for (const auto& entry : before) {
        original_values_.insert_or_assign(entry.name, entry.value);
    }
    pending_edits_ = pending_edits;
    carried_changes_ = changes;
    set_values(changes);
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

void VariablesModel::notify_all_rows_changed() { notify_rows_changed(0, rowCount() - 1); }

void VariablesModel::set_value(const std::string& name, const std::string& value) {
    for (int visible = 0; visible < rowCount(); ++visible) {
        if (row(visible).name == name) {
            row_to_change(visible).value = value;
            notify_rows_changed(visible, visible);
            return;
        }
    }
    auto& entries = rows_to_change();  // a row hidden by the filter
    if (const auto entry = std::ranges::find(entries, name, &cmake::CacheEntry::name); entry != entries.end()) {
        entry->value = value;
    }
}

void VariablesModel::set_values(const std::vector<cmake::CacheEntry>& values) {
    for (auto& entry : rows_to_change()) {
        if (const auto found = std::ranges::find(values, entry.name, &cmake::CacheEntry::name);
            found != values.end()) {
            entry.value = found->value;
        }
    }
    notify_all_rows_changed();
}

// After the reload of an undone Configure, its changes are pending again over the reloaded values.
// Any other new entries end the edits of the stack: none is pending.
void VariablesModel::carry_pending_changes() {
    if (carried_changes_.empty()) {
        pending_edits_ = 0;
        return;
    }
    set_values(std::exchange(carried_changes_, {}));
}

}  // namespace agentic_cmake::model
