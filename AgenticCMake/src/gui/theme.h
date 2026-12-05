#pragma once

// Turns a palette into the QPalette that the Fusion style of the application draws with.
#include <QColor>
#include <QPalette>
#include <QString>

#include "gui/palette.h"

namespace agentic_cmake::gui {

// The QPalette with the colors of the palette, active and disabled.
QPalette to_qpalette(const Palette& palette);

// The widget style the application uses on every platform: Fusion draws every widget from the
// QPalette roles, unlike native styles such as macOS that ignore Button and ButtonText. No
// stylesheet is applied on top of it, so Fusion draws buttons, frames, headers, menus and docks.
QString application_style();

}  // namespace agentic_cmake::gui
