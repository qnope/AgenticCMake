#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// One checkable entry of the combo box of an entry with strings.
struct ChoiceItem {
    std::string text;
    bool checked = false;

    bool operator==(const ChoiceItem&) const = default;
};

// The entries of the combo box and the value they choose.
struct ChoiceList {
    std::vector<ChoiceItem> items;
    std::string value;
};

// One item per string, only the one equal to `value` checked; a value that is not
// among the strings comes first, checked.
std::vector<ChoiceItem> choice_items(const std::vector<std::string>& strings, const std::string& value);

// The items after a click on the item at `index`: only it is checked, and its text is the value.
// `index` must be the index of an item.
ChoiceList click_choice(std::vector<ChoiceItem> items, std::size_t index);

}  // namespace agentic_cmake::gui
