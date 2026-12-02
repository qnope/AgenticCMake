#pragma once

// The built-in color palettes of the application, as pure data.
#include <compare>
#include <cstdint>
#include <span>
#include <string_view>

#include <QString>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"

namespace agentic_cmake::gui {

struct Color {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;

    friend constexpr auto operator<=>(const Color&, const Color&) = default;
};

// The color of a 0xRRGGBB value.
constexpr Color hex(std::uint32_t value) {
    return Color{.red = static_cast<std::uint8_t>(value >> 16),
                 .green = static_cast<std::uint8_t>(value >> 8),
                 .blue = static_cast<std::uint8_t>(value)};
}

// A palette: the UI colors and one color per target type.
struct Palette {
    std::string_view id;
    const char* name = "";  // Source text, translated by display_name().
    Color window;
    Color base;
    Color text;
    Color muted;
    Color border;
    Color accent;
    Color selection;
    Color executable;
    Color static_library;
    Color shared_library;
    Color interface_library;
    Color module_library;
    Color unknown;  // Imported, object, utility or unknown targets.
};

// The WCAG relative luminance of a color, from 0 (black) to 1 (white).
double relative_luminance(Color color);

// The WCAG contrast ratio of two colors, from 1 to 21, in any order.
double contrast_ratio(Color first, Color second);

// Dark, Light and High contrast, in this order.
std::span<const Palette> built_in_palettes();

// The palette with this id, or Dark when no palette has it.
Palette palette_by_id(std::string_view id);

// The translated name of the palette, for the user.
QString display_name(const Palette& palette);

// The color of the nodes of a target of this type.
Color type_color(const Palette& palette, model::TargetType type);

}  // namespace agentic_cmake::gui
