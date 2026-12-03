#include "gui/choice_list.h"
#include <iostream>
using namespace agentic_cmake::gui;
static void show(const char* title, const std::vector<ChoiceItem>& items) {
    std::cout << title << " (" << items.size() << " items)\n";
    for (std::size_t i = 0; i < items.size(); ++i)
        std::cout << "  [" << i << "] [" << (items[i].checked ? "x" : " ") << "] \"" << items[i].text << "\"\n";
}
int main() {
    std::vector<std::string> s{"Debug", "Release", "MinSizeRel"};
    auto a1 = choice_items(s, "Release");
    show("A1 strings Debug;Release;MinSizeRel value Release", a1);
    auto c = click_choice(a1, 0);
    show("A1 after click on Debug (index 0)", c.items);
    std::cout << "  new value: \"" << c.value << "\"\n";
    auto a2 = choice_items(s, "Custom");
    show("A2 value Custom", a2);
    auto c2 = click_choice(a2, 3);
    show("A2 after click on MinSizeRel (index 3)", c2.items);
    std::cout << "  new value: \"" << c2.value << "\"\n";
    auto c3 = click_choice(c2.items, 0);
    show("A2 click back on Custom (index 0)", c3.items);
    std::cout << "  new value: \"" << c3.value << "\"\n";
    show("Empty value", choice_items(s, ""));
    show("No strings, value V", choice_items({}, "V"));
}
