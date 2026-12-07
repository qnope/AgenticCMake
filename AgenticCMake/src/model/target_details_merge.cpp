#include "model/target_details_merge.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

#include "model/target_details_model.h"

namespace agentic_cmake::model {

namespace {

using Rows = std::vector<std::unique_ptr<DetailsNode>>;

// The rows of `rows` and `fresh` kept as they are, the same text and visibility at the start and
// at the end: `kept` rows at the start, `suffix` rows at the end.
struct CommonRows {
    std::size_t kept = 0;
    std::size_t suffix = 0;
};

bool same(const DetailsNode& left, const DetailsNode& right) {
    return left.text == right.text && left.visibility == right.visibility;
}

CommonRows common_rows(const Rows& rows, const Rows& fresh) {
    const auto common = std::min(rows.size(), fresh.size());
    std::size_t prefix = 0;
    while (prefix < common && same(*rows[prefix], *fresh[prefix])) {
        ++prefix;
    }
    std::size_t suffix = 0;
    while (suffix < common - prefix && same(*rows[rows.size() - 1 - suffix], *fresh[fresh.size() - 1 - suffix])) {
        ++suffix;
    }
    // Between them, the rows that both have are changed in place.
    return {.kept = common - suffix, .suffix = suffix};
}

// Removes the rows of `row` between the common rows, then inserts there those of `fresh`.
void replace_middle(DetailsNode& row, DetailsNode& fresh, CommonRows common) {
    auto& rows = row.nodes;
    auto& fresh_rows = fresh.nodes;
    const auto first = static_cast<std::ptrdiff_t>(common.kept);
    const auto old_end = static_cast<std::ptrdiff_t>(rows.size() - common.suffix);
    const auto fresh_end = static_cast<std::ptrdiff_t>(fresh_rows.size() - common.suffix);
    if (old_end > first) {
        row.begin_remove(static_cast<int>(first), static_cast<int>(old_end) - 1);
        rows.erase(rows.begin() + first, rows.begin() + old_end);
        row.end_remove();
    }
    if (fresh_end > first) {
        row.begin_insert(static_cast<int>(first), static_cast<int>(fresh_end) - 1);
        for (auto at = first; at < fresh_end; ++at) {
            fresh_rows[static_cast<std::size_t>(at)]->owner = &row;
        }
        rows.insert(rows.begin() + first, std::make_move_iterator(fresh_rows.begin() + first),
                    std::make_move_iterator(fresh_rows.begin() + fresh_end));
        row.end_insert();
    }
}

// Gives `row` the texts and the state of `fresh`, then merges their children.
void merge_row(DetailsNode& row, DetailsNode& fresh, const RowChanged& changed) {
    const auto shown = [](const DetailsNode& node) {
        return std::tie(node.text, node.visibility, node.target, node.lock, node.changed, node.condition);
    };
    const bool differs = shown(row) != shown(fresh);
    row.text = std::move(fresh.text);
    row.visibility = fresh.visibility;
    row.target = std::move(fresh.target);
    row.category = fresh.category;
    row.index = fresh.index;
    row.member = fresh.member;
    row.lock = fresh.lock;
    row.changed = fresh.changed;
    row.condition = std::move(fresh.condition);
    if (differs) {
        changed(row);
    }
    merge_rows(row, fresh, changed);
}

}  // namespace

void merge_rows(DetailsNode& row, DetailsNode& fresh, const RowChanged& changed) {
    const auto common = common_rows(row.nodes, fresh.nodes);
    const auto old_end = row.nodes.size() - common.suffix;
    const auto fresh_end = fresh.nodes.size() - common.suffix;
    for (std::size_t at = 0; at < common.kept; ++at) {
        merge_row(*row.nodes[at], *fresh.nodes[at], changed);
    }
    for (std::size_t at = 0; at < common.suffix; ++at) {
        merge_row(*row.nodes[old_end + at], *fresh.nodes[fresh_end + at], changed);
    }
    replace_middle(row, fresh, common);
}

}  // namespace agentic_cmake::model
