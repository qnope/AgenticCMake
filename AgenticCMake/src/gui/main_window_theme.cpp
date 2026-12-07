// The part of MainWindow that applies the palettes: View > Theme and the palette of the application.
#include "gui/main_window.h"

#include <ranges>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QSettings>

#include "gui/cmake_file_view.h"
#include "gui/configuration_panel.h"
#include "gui/dependency_graph_panel.h"
#include "gui/theme.h"
#include "settings/theme_setting.h"

namespace agentic_cmake::gui {

ThemeMenu theme_menu(std::string_view current_id) {
    ThemeMenu menu;
    for (const auto& palette : built_in_palettes()) {
        menu.entries.push_back({.id = std::string(palette.id), .name = display_name(palette),
                                .checked = palette.id == current_id});
    }
    return menu;
}

Palette choose_palette(QSettings& settings, std::string_view id) {
    const auto palette = palette_by_id(id);
    settings::write_theme_id(settings, palette.id);
    return palette;
}

Palette startup_palette(const QSettings& settings) { return palette_by_id(settings::read_theme_id(settings)); }

void apply_to_application(const Palette& palette) {
    QApplication::setStyle(application_style());
    QApplication::setPalette(to_qpalette(palette));
    static_cast<QApplication*>(QCoreApplication::instance())->setStyleSheet(to_stylesheet(palette));
}

void MainWindow::apply_palette(const Palette& palette) {
    apply_to_application(palette);
    graph_panel_->set_palette(palette);
    show_pending();
    file_view_->set_palette(palette);
    configuration_panel_->set_palette(palette);
    const auto menu = theme_menu(palette.id);
    for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
        action->setChecked(entry.checked);
    }
}

std::array<QAction*, 3> MainWindow::theme_actions() const {
    return {ui_.action_theme_dark, ui_.action_theme_light, ui_.action_theme_high_contrast};
}

void MainWindow::connect_theme_menu() {
    const auto menu = theme_menu("");
    auto* group = new QActionGroup(this);
    group->setExclusive(menu.exclusive);
    for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, id = entry.id] {
            QSettings settings;
            apply_palette(choose_palette(settings, id));
        });
    }
}

}  // namespace agentic_cmake::gui
