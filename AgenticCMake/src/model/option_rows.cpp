#include "model/option_rows.h"

#include <algorithm>
#include <ranges>

#include "cmake/cmake_cache.h"
#include "model/project.h"

namespace agentic_cmake::model {

namespace {

OptionRow row_of(const cmake::CacheEntry& entry, const std::vector<DeclaredOption>& options) {
    const auto option = std::ranges::find(options, entry.name, &DeclaredOption::name);
    if (option == options.end()) {
        return {};
    }
    return {.option = true, .editable = option->editable};
}

}  // namespace

std::vector<OptionRow> option_rows(const std::vector<cmake::CacheEntry>& entries,
                                   const std::vector<DeclaredOption>& options) {
    return entries | std::views::transform([&](const auto& entry) { return row_of(entry, options); }) |
           std::ranges::to<std::vector>();
}

}  // namespace agentic_cmake::model
