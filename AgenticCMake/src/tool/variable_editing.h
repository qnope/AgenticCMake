#pragma once

#include <expected>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The edits of the CMake cache variables of the loaded project, with no Qt: the values set and not yet
// configured stay pending. Each set_variable() is a command "Set <name>" pushed on the command stack, whose
// undo gives back the value before. "Configure" is a command too: it runs the reconfigure with the pending
// values; its undo reconfigures with the values before them and makes them pending again.
class VariableEditing {
public:
    // Reconfigures the project with these changes (-D of each entry).
    using ConfigureFunction = std::function<void(const std::vector<cmake::CacheEntry>&)>;
    using Listener = std::function<void()>;

    // The stack must outlive the editing.
    VariableEditing(CommandStack& stack, ConfigureFunction configure);

    // The entries loaded from the cache. A pending value stays pending when its entry is still there with
    // another value; the other pending values are dropped.
    void set_entries(std::vector<cmake::CacheEntry> entries);
    // The loaded entries, each with its pending value when it has one, in the order of the cache.
    [[nodiscard]] const std::vector<cmake::CacheEntry>& entries() const { return entries_; }
    [[nodiscard]] bool has_changes() const;
    // The entries whose value is pending, with this value, in the order of the cache.
    [[nodiscard]] std::vector<cmake::CacheEntry> changes() const;

    // Pushes the command "Set <name>" that makes the value pending, as check_variable_value() gives it.
    // Refused, pushing nothing, for an unknown name and for a value that check_variable_value() refuses.
    std::expected<void, std::string> set_variable(const std::string& name, const std::string& value);
    // Pushes the command "Configure" of the pending values, which runs them; nothing without pending value.
    void configure_variables();
    // Drops the pending values, without command.
    void discard_variables();
    // Undoes the edits pushed since the last Configure (they stay on the redo side), then drops the values
    // still pending.
    void cancel();
    // The reconfigure of the last Configure failed: its values are pending again over the values before them.
    // Nothing once the entries of a later load were set.
    void configure_failed();
    // Called each time the entries or their pending values change.
    void add_listener(Listener listener);

    // Used by the commands of variable_commands.h.
    // Sets the value of the named entry, counted as one more (done = true) or one less pending edit.
    void apply_edit(const std::string& name, const std::string& value, bool done);
    // Forgets the pending values once configured, and returns how many edits made them.
    int forget_pending_edits();
    // Makes the changes pending again over the values before them.
    void restore_pending(const std::vector<cmake::CacheEntry>& changes, const std::vector<cmake::CacheEntry>& before,
                         int pending_edits);

private:
    [[nodiscard]] bool is_changed(const cmake::CacheEntry& entry) const;
    void remember_loaded_values();
    void forget_configured();
    // Sets the value of each entry named in `values`.
    void set_values(const std::vector<cmake::CacheEntry>& values);
    void notify() const;

    CommandStack& stack_;
    ConfigureFunction configure_;
    std::vector<cmake::CacheEntry> entries_;
    // The value of each entry before its pending value.
    std::map<std::string, std::string> loaded_values_;
    // The number of done edits since the last Configure: the ones "Cancel" undoes.
    int pending_edits_ = 0;
    // True after an undone Configure, until the reload of its reconfigure: the edits before it stay counted.
    bool keep_pending_edits_ = false;
    std::vector<Listener> listeners_;
    // The values of the last Configure and the values before them, until the entries of the next load are set.
    std::vector<cmake::CacheEntry> configured_;
    std::vector<cmake::CacheEntry> configured_before_;
};

}  // namespace agentic_cmake::tool
