#pragma once

#include <functional>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// Called on each row whose texts or state the merge changed.
using RowChanged = std::function<void(const DetailsNode&)>;

// Makes the children of `row` those of `fresh`, in place, so that views keep their expanded rows
// and their current index: the rows kept get the texts and the state of `fresh` (`changed` is
// called on those that differ), only the added or removed rows are inserted or removed. It may
// take the nodes of `fresh`.
void merge_rows(DetailsNode& row, DetailsNode& fresh, const RowChanged& changed);

}  // namespace agentic_cmake::model
