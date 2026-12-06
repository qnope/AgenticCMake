#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <QString>

#include "cmake/cmake_cache.h"
#include "model/fwd_decls.h"
#include "model/table_model.h"

namespace agentic_cmake::model {

using VariablesTable = TableModel<cmake::CacheEntry, 3>;

// The table of the cache entries: Name, Value, Type, with the help as tooltip.
// It shows the entries whose name contains the name filter (ignoring case), and the
// advanced entries only when asked.
// The Value cell of a BOOL entry is checkable (ON / OFF), the one of another entry
// (except INTERNAL) is editable as text. setData() changes no row: it forwards the new value
// to the edit function, which gives back the pending values with set_pending(). A row given
// as pending shows its pending value and is bold (Qt::FontRole holds true; the model has no
// Qt Gui, so the view makes the font bold).
// Set read-only, no cell is editable or checkable and setData() forwards nothing.
class VariablesModel : public VariablesTable {
public:
    static constexpr int ValueColumn = 1;
    // The strings (STRINGS property) of an entry, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole;

    // Asks to set the value of the named entry.
    using EditFunction = std::function<void(const std::string& name, const std::string& value)>;

    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr);

    // Shows the loaded entries, with no pending value.
    void set_entries(std::vector<cmake::CacheEntry> entries);
    // Shows these values as pending over the loaded ones; the other rows show their loaded value.
    void set_pending(const std::vector<cmake::CacheEntry>& pending);
    void set_edit_function(EditFunction edit);
    void set_name_filter(const QString& filter);
    void set_show_advanced(bool show);
    void set_read_only(bool read_only);
    bool is_read_only() const;
    bool has_pending() const;

    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

private:
    void apply_filter();
    void notify_all_rows_changed();

    QString name_filter_;
    bool show_advanced_ = false;
    bool read_only_ = false;
    EditFunction edit_;
    // The value of each entry as loaded.
    std::map<std::string, std::string> loaded_values_;
    std::set<std::string> pending_names_;
};

}  // namespace agentic_cmake::model
