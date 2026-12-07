#include "gui/view_menu.h"

#include <QCoreApplication>

namespace agentic_cmake::gui {

namespace {

// The titles of the docks, in the order of the View menu.
std::array<QString, PanelCount> panel_titles() {
    const auto title = [](const char* text) { return QCoreApplication::translate("MainWindow", text); };
    return {title("Project"),        title("Dependency graph"),         title("Variables"), title("Target"),
            title("Presets"),        title("Preset details"),           title("Configuration and output"),
            title("Prompt")};
}

}  // namespace

std::vector<ViewMenuItem> view_menu(const std::array<bool, PanelCount>& shown) {
    std::vector<ViewMenuItem> items;
    const auto titles = panel_titles();
    for (std::size_t panel = 0; panel < PanelCount; ++panel) {
        items.push_back({.kind = ViewItemKind::Panel, .panel = static_cast<int>(panel), .title = titles[panel],
                         .checked = shown[panel]});
    }
    items.push_back({.kind = ViewItemKind::Separator});
    items.push_back({.kind = ViewItemKind::ThemeSubmenu, .title = QCoreApplication::translate("MainWindow", "&Theme")});
    return items;
}

}  // namespace agentic_cmake::gui
