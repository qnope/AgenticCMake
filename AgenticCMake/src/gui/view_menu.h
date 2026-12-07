#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include <QString>

namespace agentic_cmake::gui {

// The panels of the main window, each in its dock: Project, Dependency graph, Variables, Target, Presets, Preset
// details, Configuration and output, Prompt.
inline constexpr std::size_t PanelCount = 8;

enum class ViewItemKind { Panel, Separator, ThemeSubmenu };

// An item of the View menu: the checkable entry of a panel (its index in the order above, the title of its dock,
// checked when the panel is shown), a separator, or the Theme submenu.
struct ViewMenuItem {
    ViewItemKind kind = ViewItemKind::Panel;
    int panel = -1;
    QString title{};
    bool checked = false;
};

// The View menu: one entry per panel, in the order above, checked when `shown` says so, then the Theme submenu.
std::vector<ViewMenuItem> view_menu(const std::array<bool, PanelCount>& shown);

}  // namespace agentic_cmake::gui
