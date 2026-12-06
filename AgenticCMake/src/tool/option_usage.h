#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// A use of an option that the app does not change (B12): the file of the call, relative to the project root,
// and its first line.
struct LockedUse {
    std::string file{};
    int line = 0;

    friend bool operator==(const LockedUse&, const LockedUse&) = default;
};

// The usage report shown before deleting the option `name` (B19): one line per target or directory whose
// recognized condition uses it, `<name>: <condition after the delete>; …`, with ` (removes <values>)` for the
// values that the delete removes, then one line `<file>:<line>: not changed` per locked use. Empty when
// nothing uses the option.
std::vector<std::string> delete_usage_report(const PendingProject& pending, std::string_view name,
                                             const std::vector<LockedUse>& locked_uses);

// The usage report shown before renaming the option `name` to `new_name`, as delete_usage_report, with the
// conditions after the rename and no removed value.
std::vector<std::string> rename_usage_report(const PendingProject& pending, std::string_view name,
                                             std::string_view new_name, const std::vector<LockedUse>& locked_uses);

}  // namespace agentic_cmake::tool
