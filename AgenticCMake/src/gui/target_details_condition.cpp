#include "gui/target_details_panel.h"

#include <algorithm>

#include "model/target_details_model.h"

// The pure helpers of the Condition column of the target details panel.
namespace agentic_cmake::gui {

using model::TargetDetailsModel;

std::optional<ValueRef> condition_value(const model::TargetDetailsModel& details, const QModelIndex& index,
                                        bool read_only) {
    if (read_only || !index.isValid() || index.column() != TargetDetailsModel::ConditionColumn ||
        !index.data(TargetDetailsModel::ConditionEditableRole).toBool()) {
        return std::nullopt;
    }
    const auto& row = details.node(index);
    if (!row.category) {
        return std::nullopt;
    }
    return ValueRef{.category = *row.category, .index = row.index};
}

int condition_column_width(int view_width, int contents_width) {
    constexpr int ReadableWidth = 120;
    return std::min(contents_width, std::max(view_width / 3, ReadableWidth));
}

}  // namespace agentic_cmake::gui
