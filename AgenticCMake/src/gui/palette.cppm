module;

// The built-in color palettes of the application, as pure data.
export module agentic_cmake.gui.palette;

import std;
import agentic_cmake.qt.core;
import agentic_cmake.model.project;

export namespace agentic_cmake::gui {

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

namespace agentic_cmake::gui {

namespace {

// The names are marked for lupdate with the "Palette" context.
constexpr std::array Palettes{
    Palette{.id = "dark", .name = "Dark",
            .window = hex(0x1e1f22), .base = hex(0x2b2d30), .text = hex(0xdfe1e5), .muted = hex(0x8c9096),
            .border = hex(0x3c3f44), .accent = hex(0x4c8dff), .selection = hex(0x2e436e),
            .executable = hex(0x4c8dff), .static_library = hex(0x3fb68b), .shared_library = hex(0xe0a030),
            .interface_library = hex(0xa77bf3), .module_library = hex(0xe06c9f), .unknown = hex(0x7d838c)},
    Palette{.id = "light", .name = "Light",
            .window = hex(0xf7f8fa), .base = hex(0xffffff), .text = hex(0x1f2328), .muted = hex(0x5f6670),
            .border = hex(0xd0d4da), .accent = hex(0x1f5fcf), .selection = hex(0xcfe0ff),
            .executable = hex(0x1f5fcf), .static_library = hex(0x1a7f5a), .shared_library = hex(0x9a6100),
            .interface_library = hex(0x7a4fd0), .module_library = hex(0xb8306e), .unknown = hex(0x5f6670)},
    Palette{.id = "high-contrast", .name = "High contrast",
            .window = hex(0x000000), .base = hex(0x000000), .text = hex(0xffffff), .muted = hex(0xd0d0d0),
            .border = hex(0xffffff), .accent = hex(0xffd23f), .selection = hex(0x1a3a8f),
            .executable = hex(0x5fa8ff), .static_library = hex(0x4ee0a0), .shared_library = hex(0xffd23f),
            .interface_library = hex(0xc9a0ff), .module_library = hex(0xff7ab8), .unknown = hex(0xc0c0c0)},
};

double linear_channel(std::uint8_t channel) {
    const double value = channel / 255.0;
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

}  // namespace

double relative_luminance(Color color) {
    return 0.2126 * linear_channel(color.red) + 0.7152 * linear_channel(color.green) +
           0.0722 * linear_channel(color.blue);
}

double contrast_ratio(Color first, Color second) {
    const double first_luminance = relative_luminance(first);
    const double second_luminance = relative_luminance(second);
    const double lighter = std::max(first_luminance, second_luminance);
    const double darker = std::min(first_luminance, second_luminance);
    return (lighter + 0.05) / (darker + 0.05);
}

std::span<const Palette> built_in_palettes() {
    return Palettes;
}

Palette palette_by_id(std::string_view id) {
    const auto found = std::ranges::find(Palettes, id, &Palette::id);
    return found == Palettes.end() ? Palettes.front() : *found;
}

QString display_name(const Palette& palette) {
    return QCoreApplication::translate("Palette", palette.name);
}

Color type_color(const Palette& palette, model::TargetType type) {
    using enum model::TargetType;
    switch (type) {
    case Executable: return palette.executable;
    case StaticLibrary: return palette.static_library;
    case SharedLibrary: return palette.shared_library;
    case InterfaceLibrary: return palette.interface_library;
    case ModuleLibrary: return palette.module_library;
    default: return palette.unknown;
    }
}

}  // namespace agentic_cmake::gui
