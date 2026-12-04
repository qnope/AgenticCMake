#pragma once

#include <map>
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
// (except INTERNAL) is editable as text. A changed value stays pending: its row is bold
// (Qt::FontRole holds true; the model has no Qt Gui, so the view makes the font bold)
// until the changes are discarded or new entries are set.
// Set read-only, no cell is editable or checkable and setData() changes nothing.
class VariablesModel : public VariablesTable {
public:
    static constexpr int ValueColumn = 1;
    // The strings (STRINGS property) of an entry, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole;

    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr);

    void set_entries(std::vector<cmake::CacheEntry> entries);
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

private:
    void apply_filter();
    void remember_original_values();
    bool is_changed(const cmake::CacheEntry& entry) const;
    void notify_rows_changed(int first, int last);

    QString name_filter_;
    bool show_advanced_ = false;
    bool read_only_ = false;
    std::map<std::string, std::string> original_values_;
};

}  // namespace agentic_cmake::model
