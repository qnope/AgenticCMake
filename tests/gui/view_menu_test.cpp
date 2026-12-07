#include <array>
#include <vector>

#include <gtest/gtest.h>

#include <QString>
#include <QStringList>

#include "gui/view_menu.h"

using namespace agentic_cmake;
using gui::ViewItemKind;

namespace {

std::array<bool, gui::PanelCount> all_shown() {
    std::array<bool, gui::PanelCount> shown{};
    shown.fill(true);
    return shown;
}

}  // namespace

TEST(ViewMenu, ListsTheEightPanelsInOrderThenTheThemeSubmenu) {
    const auto items = gui::view_menu(all_shown());
    QStringList panels;
    for (const auto& item : items) {
        if (item.kind == ViewItemKind::Panel) {
            panels.append(item.title);
        }
    }
    EXPECT_EQ(panels, (QStringList{"Project", "Dependency graph", "Variables", "Target", "Presets", "Preset details",
                                   "Configuration and output", "Prompt"}));
    ASSERT_FALSE(items.empty());
    EXPECT_EQ(items.back().kind, ViewItemKind::ThemeSubmenu);
    EXPECT_EQ(items.front().kind, ViewItemKind::Panel);
}

TEST(ViewMenu, AShownPanelIsCheckedAndAClosedOneUnchecked) {
    auto shown = all_shown();
    shown[2] = false;  // Variables
    shown[7] = false;  // Prompt
    std::vector<bool> checked;
    for (const auto& item : gui::view_menu(shown)) {
        if (item.kind == ViewItemKind::Panel) {
            checked.push_back(item.checked);
        }
    }
    EXPECT_EQ(checked, (std::vector<bool>{true, true, false, true, true, true, true, false}));
}

TEST(ViewMenu, PanelEntriesAreTheIndexOfTheirPanel) {
    int index = 0;
    for (const auto& item : gui::view_menu(all_shown())) {
        if (item.kind == ViewItemKind::Panel) {
            EXPECT_EQ(item.panel, index++);
        }
    }
    EXPECT_EQ(index, static_cast<int>(gui::PanelCount));
}
