#include "tool/variable_editing.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "tool/command_stack.h"
#include "tool/variable_check.h"
#include "tool/variable_commands.h"

namespace agentic_cmake::tool {

namespace {

const cmake::CacheEntry* find_entry(const std::vector<cmake::CacheEntry>& entries, const std::string& name) {
    const auto found = std::ranges::find(entries, name, &cmake::CacheEntry::name);
    return found == entries.end() ? nullptr : &*found;
}

}  // namespace

VariableEditing::VariableEditing(CommandStack& stack, ConfigureFunction configure)
    : stack_(stack), configure_(std::move(configure)) {}

void VariableEditing::set_entries(std::vector<cmake::CacheEntry> entries) {
    auto pending = changes();
    entries_ = std::move(entries);
    remember_loaded_values();
    std::erase_if(pending, [this](const cmake::CacheEntry& change) {
        const auto* entry = find_entry(entries_, change.name);
        return entry == nullptr || entry->value == change.value;
    });
    if (!std::exchange(keep_pending_edits_, false)) {
        pending_edits_ = 0;
    }
    forget_configured();
    set_values(pending);
}

bool VariableEditing::has_changes() const {
    return std::ranges::any_of(entries_, [this](const cmake::CacheEntry& entry) { return is_changed(entry); });
}

std::vector<cmake::CacheEntry> VariableEditing::changes() const {
    std::vector<cmake::CacheEntry> changed;
    std::ranges::copy_if(entries_, std::back_inserter(changed),
                         [this](const cmake::CacheEntry& entry) { return is_changed(entry); });
    return changed;
}

std::expected<void, std::string> VariableEditing::set_variable(const std::string& name, const std::string& value) {
    const auto* entry = find_entry(entries_, name);
    if (entry == nullptr) {
        return std::unexpected{QCoreApplication::translate("VariableEditing", "Unknown variable %1")
                                   .arg(QString::fromStdString(name))
                                   .toStdString()};
    }
    auto checked = check_variable_value(*entry, value);
    if (!checked) {
        return std::unexpected{std::move(checked.error())};
    }
    stack_.push(std::make_unique<SetVariableCommand>(*this, name, entry->value, std::move(*checked)));
    return {};
}

void VariableEditing::configure_variables() {
    auto changed = changes();
    if (changed.empty()) {
        return;
    }
    auto before = changed;
    for (auto& entry : before) {
        entry.value = loaded_values_.at(entry.name);
    }
    stack_.push(std::make_unique<ConfigureVariablesCommand>(*this, std::move(changed), std::move(before), configure_));
}

void VariableEditing::discard_variables() {
    for (auto& entry : entries_) {
        entry.value = loaded_values_.at(entry.name);
    }
    notify();
}

void VariableEditing::cancel() {
    while (pending_edits_ > 0 && stack_.can_undo()) {
        stack_.undo();
    }
    if (has_changes()) {
        discard_variables();
    }
}

void VariableEditing::configure_failed() {
    if (configured_.empty()) {
        return;
    }
    for (const auto& entry : configured_before_) {
        loaded_values_.insert_or_assign(entry.name, entry.value);
    }
    const auto configured = std::exchange(configured_, {});
    configured_before_.clear();
    set_values(configured);
}

void VariableEditing::add_listener(Listener listener) { listeners_.push_back(std::move(listener)); }

void VariableEditing::apply_edit(const std::string& name, const std::string& value, bool done) {
    pending_edits_ += done ? 1 : -1;
    set_values({cmake::CacheEntry{.name = name, .value = value}});
}

int VariableEditing::forget_pending_edits() {
    keep_pending_edits_ = false;
    configured_ = changes();
    configured_before_ = configured_;
    for (auto& entry : configured_before_) {
        entry.value = loaded_values_.at(entry.name);
    }
    for (auto& entry : entries_) {
        loaded_values_.insert_or_assign(entry.name, entry.value);
    }
    notify();
    return std::exchange(pending_edits_, 0);
}

void VariableEditing::restore_pending(const std::vector<cmake::CacheEntry>& changes,
                                      const std::vector<cmake::CacheEntry>& before, int pending_edits) {
    for (const auto& entry : before) {
        loaded_values_.insert_or_assign(entry.name, entry.value);
    }
    pending_edits_ = pending_edits;
    keep_pending_edits_ = true;
    forget_configured();
    set_values(changes);
}

void VariableEditing::forget_configured() {
    configured_.clear();
    configured_before_.clear();
}

bool VariableEditing::is_changed(const cmake::CacheEntry& entry) const {
    const auto loaded = loaded_values_.find(entry.name);
    return loaded != loaded_values_.end() && loaded->second != entry.value;
}

void VariableEditing::remember_loaded_values() {
    loaded_values_.clear();
    for (const auto& entry : entries_) {
        loaded_values_.emplace(entry.name, entry.value);
    }
}

void VariableEditing::set_values(const std::vector<cmake::CacheEntry>& values) {
    for (auto& entry : entries_) {
        if (const auto* value = find_entry(values, entry.name)) {
            entry.value = value->value;
        }
    }
    notify();
}

void VariableEditing::notify() const {
    for (const auto& listener : listeners_) {
        listener();
    }
}

}  // namespace agentic_cmake::tool
