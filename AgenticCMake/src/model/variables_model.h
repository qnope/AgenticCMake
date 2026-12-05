#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <QString>

#include "cmake/cmake_cache.h"
#include "model/command.h"  // the own CommandStack destroys its commands
#include "model/command_stack.h"
#include "model/fwd_decls.h"
#include "model/table_model.h"

namespace agentic_cmake::model {

using VariablesTable = TableModel<cmake::CacheEntry, 3>;

// The table of the cache entries: Name, Value, Type, with the help as tooltip.
// It shows the entries whose name contains the name filter (ignoring case), and the
// advanced entries only when asked.
// The Value cell of a BOOL entry is checkable (ON / OFF), the one of another entry
// (except INTERNAL) is editable as text. A changed value stays pending: its row is bold
// (Qt::FontRole holds true; the model has no Qt Gui, so the view makes the font bold)
// until the changes are discarded or new entries are set.
// Each edit of setData() is a command pushed on the command stack (its own one until another is
// set): its undo gives back the old value. "Configure" is a command too, whose undo reconfigures
// with the old values and makes the changes pending again.
// Set read-only, no cell is editable or checkable and setData() changes nothing.
class VariablesModel : public VariablesTable {
public:
    static constexpr int ValueColumn = 1;
    // The strings (STRINGS property) of an entry, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole;

    // Reconfigures the project with these changes (-D of each entry).
    using ConfigureFunction = std::function<void(const std::vector<cmake::CacheEntry>&)>;

    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr);

    // Shows the entries, with no pending change, except after an undone Configure: its changes stay pending.
    void set_entries(std::vector<cmake::CacheEntry> entries);
    // The stack the edits are pushed on; it must outlive the model's use of it.
    void set_command_stack(CommandStack& stack);
    void set_name_filter(const QString& filter);
    void set_show_advanced(bool show);
    void set_read_only(bool read_only);
    bool is_read_only() const;

    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

    bool has_changes() const;
    // The changed entries with their new values, in the order of the cache.
    std::vector<cmake::CacheEntry> changes() const;
    void discard_changes();
    // Undoes the edits pushed since the last Configure; they stay on the redo side.
    void cancel();
    // Pushes the Configure command of the pending changes, which runs them; nothing without changes.
    void configure(ConfigureFunction run);

    // Used by the commands of variable_commands.h.
    // Sets the value of the named entry, counted as one more (done = true) or one less pending edit.
    void apply_edit(const std::string& name, const std::string& value, bool done);
    // Forgets the pending edits once configured, and returns how many they were.
    int forget_pending_edits();
    // Makes the changes pending again over the values before them, also after the next set_entries.
    void restore_pending(const std::vector<cmake::CacheEntry>& changes, const std::vector<cmake::CacheEntry>& before,
                         int pending_edits);

private:
    void apply_filter();
    void remember_original_values();
    bool is_changed(const cmake::CacheEntry& entry) const;
    void notify_rows_changed(int first, int last);
    void notify_all_rows_changed();
    void set_value(const std::string& name, const std::string& value);
    // Sets the value of each entry named in `values`.
    void set_values(const std::vector<cmake::CacheEntry>& values);
    void carry_pending_changes();

    QString name_filter_;
    bool show_advanced_ = false;
    bool read_only_ = false;
    std::map<std::string, std::string> original_values_;
    CommandStack own_stack_;
    CommandStack* stack_ = &own_stack_;
    // The number of done edits since the last Configure: the ones "Cancel" undoes.
    int pending_edits_ = 0;
    // The changes of an undone Configure, pending again after the reload of its reconfigure.
    std::vector<cmake::CacheEntry> carried_changes_;
};

}  // namespace agentic_cmake::model
