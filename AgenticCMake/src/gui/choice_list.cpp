#include "gui/choice_list.h"

#include <algorithm>

namespace agentic_cmake::gui {

std::vector<ChoiceItem> choice_items(const std::vector<std::string>& strings, const std::string& value) {
    std::vector<ChoiceItem> items;
    if (std::ranges::find(strings, value) == strings.end()) {
        items.push_back({value, true});
    }
    for (const auto& text : strings) {
        items.push_back({text, text == value});
    }
    return items;
}

ChoiceList click_choice(std::vector<ChoiceItem> items, std::size_t index) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        items[i].checked = i == index;
    }
    auto value = items.at(index).text;
    return {std::move(items), std::move(value)};
}

}  // namespace agentic_cmake::gui
