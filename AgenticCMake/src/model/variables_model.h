#pragma once

#include <vector>

#include <QString>

#include "cmake/cmake_cache.h"
#include "model/fwd_decls.h"
#include "model/table_model.h"

namespace agentic_cmake::model {

using VariablesTable = TableModel<cmake::CacheEntry, 3>;

// The read-only table of the cache entries: Name, Value, Type, with the help as tooltip.
// It shows the entries whose name contains the name filter (ignoring case), and the
// advanced entries only when asked.
class VariablesModel : public VariablesTable {
public:
    explicit VariablesModel(std::vector<cmake::CacheEntry> entries = {}, QObject* parent = nullptr);

    void set_entries(std::vector<cmake::CacheEntry> entries);
    void set_name_filter(const QString& filter);
    void set_show_advanced(bool show);

private:
    void apply_filter();

    QString name_filter_;
    bool show_advanced_ = false;
};

}  // namespace agentic_cmake::model
