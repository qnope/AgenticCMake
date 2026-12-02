#pragma once

// Turns a palette into the QPalette and the stylesheet the application applies.
#include <QColor>
#include <QPalette>
#include <QString>

#include "gui/palette.h"

namespace agentic_cmake::gui {

// The QPalette with the colors of the palette, active and disabled.
QPalette to_qpalette(const Palette& palette);

// The stylesheet that draws borders, focus and selection with the palette colors.
QString to_stylesheet(const Palette& palette);

// The widget style the application must use: Fusion honours every QPalette role,
// unlike native styles such as macOS that ignore Button and ButtonText.
QString application_style();

}  // namespace agentic_cmake::gui
