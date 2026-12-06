#pragma once

#include <vector>

#include "cmake/fwd_decls.h"
#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// What a row of the Variables panel allows: "Edit option…" and "Delete option" need an editable option.
struct OptionRow {
    bool option = false;    // the entry is named as a declared option
    bool editable = false;  // that declared option is editable

    friend bool operator==(const OptionRow&, const OptionRow&) = default;
};

// The row of each entry of the Variables panel, in the order of the entries.
std::vector<OptionRow> option_rows(const std::vector<cmake::CacheEntry>& entries,
                                   const std::vector<DeclaredOption>& options);

}  // namespace agentic_cmake::model
