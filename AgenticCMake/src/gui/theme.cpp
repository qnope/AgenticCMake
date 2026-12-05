#include "gui/theme.h"

#include <array>
#include <utility>

namespace agentic_cmake::gui {

namespace {

QColor to_qcolor(Color color) {
    return QColor(color.red, color.green, color.blue);
}

}  // namespace

QPalette to_qpalette(const Palette& palette) {
    QPalette result;
    // Fusion draws the frames, separators and button outlines with Mid and Dark.
    const std::array<std::pair<QPalette::ColorRole, Color>, 15> roles{{
        {QPalette::Window, palette.window},       {QPalette::WindowText, palette.text},
        {QPalette::Base, palette.base},           {QPalette::AlternateBase, palette.window},
        {QPalette::Text, palette.text},           {QPalette::Button, palette.base},
        {QPalette::ButtonText, palette.text},     {QPalette::ToolTipBase, palette.base},
        {QPalette::ToolTipText, palette.text},    {QPalette::Highlight, palette.selection},
        {QPalette::HighlightedText, palette.text}, {QPalette::Link, palette.accent},
        {QPalette::Mid, palette.border},          {QPalette::Dark, palette.border},
        {QPalette::PlaceholderText, palette.muted},
    }};
    for (const auto& [role, color] : roles) {
        result.setColor(role, to_qcolor(color));
    }
    for (const auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) {
        result.setColor(QPalette::Disabled, role, to_qcolor(palette.muted));
    }
    return result;
}

QString application_style() {
    return QString::fromLatin1("Fusion");
}

}  // namespace agentic_cmake::gui
