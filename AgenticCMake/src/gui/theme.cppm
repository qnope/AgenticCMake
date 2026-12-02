module;

#include <QColor>
#include <QPalette>
#include <QString>

// Turns a palette into the QPalette and the stylesheet the application applies.
export module agentic_cmake.gui.theme;

import std;
import agentic_cmake.gui.palette;

export {
    using ::QColor;
    using ::QPalette;
}

export namespace agentic_cmake::gui {

// The QPalette with the colors of the palette, active and disabled.
QPalette to_qpalette(const Palette& palette);

// The stylesheet that draws borders, focus and selection with the palette colors.
QString to_stylesheet(const Palette& palette);

// The widget style the application must use: Fusion honours every QPalette role,
// unlike native styles such as macOS that ignore Button and ButtonText.
QString application_style();

}  // namespace agentic_cmake::gui

namespace agentic_cmake::gui {

namespace {

QColor to_qcolor(Color color) {
    return QColor(color.red, color.green, color.blue);
}

QString name(Color color) {
    return to_qcolor(color).name();
}

}  // namespace

QPalette to_qpalette(const Palette& palette) {
    QPalette result;
    const std::array<std::pair<QPalette::ColorRole, Color>, 12> roles{{
        {QPalette::Window, palette.window},       {QPalette::WindowText, palette.text},
        {QPalette::Base, palette.base},           {QPalette::AlternateBase, palette.window},
        {QPalette::Text, palette.text},           {QPalette::Button, palette.base},
        {QPalette::ButtonText, palette.text},     {QPalette::ToolTipBase, palette.base},
        {QPalette::ToolTipText, palette.text},    {QPalette::Highlight, palette.selection},
        {QPalette::HighlightedText, palette.text}, {QPalette::Link, palette.accent},
    }};
    for (const auto& [role, color] : roles) {
        result.setColor(role, to_qcolor(color));
    }
    for (const auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) {
        result.setColor(QPalette::Disabled, role, to_qcolor(palette.muted));
    }
    return result;
}

QString to_stylesheet(const Palette& palette) {
    // %1 border, %2 accent, %3 window, %4 base, %5 text, %6 selection, %7 muted
    return QString(
               "QAbstractScrollArea, QLineEdit, QComboBox, QDockWidget { border: 1px solid %1; }\n"
               "QLineEdit:focus, QComboBox:focus, QAbstractScrollArea:focus { border: 1px solid %2; }\n"
               "QSplitter::handle { background: %1; }\n"
               "QPushButton { color: %5; background: %4; border: 1px solid %1; padding: 3px 12px; }\n"
               "QPushButton:hover, QToolButton:hover { border: 1px solid %2; }\n"
               "QPushButton:pressed, QToolButton:pressed { background: %6; }\n"
               "QPushButton:disabled, QToolButton:disabled { color: %7; }\n"
               "QToolButton { color: %5; background: %4; border: 1px solid %1; padding: 2px; }\n"
               "QDockWidget { color: %5; }\n"
               "QDockWidget::title { background: %3; color: %5; padding: 4px; }\n"
               "QDockWidget::close-button, QDockWidget::float-button { background: %7; border: 1px solid %1; }\n"
               "QDockWidget::close-button:hover, QDockWidget::float-button:hover { border: 1px solid %2; }\n"
               "QHeaderView::section { color: %5; background: %3; border: 1px solid %1; padding: 2px; }\n"
               "QMenuBar { color: %5; background: %3; }\n"
               "QMenuBar::item:selected { background: %6; }\n"
               "QMenu { color: %5; background: %4; border: 1px solid %1; }\n"
               "QMenu::item:selected { background: %6; }\n"
               "QMenu::item:disabled { color: %7; }\n"
               "QCheckBox { color: %5; }\n"
               "QComboBox { color: %5; background: %4; }\n"
               "QComboBox QAbstractItemView { color: %5; background: %4; selection-background-color: %6; }\n")
        .arg(name(palette.border), name(palette.accent), name(palette.window), name(palette.base),
             name(palette.text), name(palette.selection), name(palette.muted));
}

QString application_style() {
    return QStringLiteral("Fusion");
}

}  // namespace agentic_cmake::gui
