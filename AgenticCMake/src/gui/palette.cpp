#include "gui/palette.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <QCoreApplication>

#include "model/project.h"

namespace agentic_cmake::gui {

namespace {

// The names are marked for lupdate with the "Palette" context.
constexpr std::array Palettes{
    Palette{.id = "dark", .name = "Dark",
            .window = hex(0x1e1f22), .base = hex(0x2b2d30), .text = hex(0xdfe1e5), .muted = hex(0x8c9096),
            .border = hex(0x3c3f44), .accent = hex(0x4c8dff), .selection = hex(0x2e436e),
            .line_highlight = hex(0x4a4320),
            .syntax_command = hex(0x8cc4ff), .syntax_variable = hex(0xd8a8ff), .syntax_string = hex(0x93d69a),
            .syntax_comment = hex(0xb4b8bf),
            .executable = hex(0x4c8dff), .static_library = hex(0x3fb68b), .shared_library = hex(0xe0a030),
            .interface_library = hex(0xa77bf3), .module_library = hex(0xe06c9f), .unknown = hex(0x7d838c),
            .external = hex(0x3a9fb0)},
    Palette{.id = "light", .name = "Light",
            .window = hex(0xf7f8fa), .base = hex(0xffffff), .text = hex(0x1f2328), .muted = hex(0x5f6670),
            .border = hex(0xd0d4da), .accent = hex(0x1f5fcf), .selection = hex(0xcfe0ff),
            .line_highlight = hex(0xfff0a8),
            .syntax_command = hex(0x1f4fb0), .syntax_variable = hex(0x7a2f98), .syntax_string = hex(0x1f6b25),
            .syntax_comment = hex(0x5a606a),
            .executable = hex(0x1f5fcf), .static_library = hex(0x1a7f5a), .shared_library = hex(0x9a6100),
            .interface_library = hex(0x7a4fd0), .module_library = hex(0xb8306e), .unknown = hex(0x5f6670),
            .external = hex(0x1f7a8c)},
    Palette{.id = "high-contrast", .name = "High contrast",
            .window = hex(0x000000), .base = hex(0x000000), .text = hex(0xffffff), .muted = hex(0xd0d0d0),
            .border = hex(0xffffff), .accent = hex(0xffd23f), .selection = hex(0x1a3a8f),
            .line_highlight = hex(0x4a3d00),
            .syntax_command = hex(0x9ccfff), .syntax_variable = hex(0xe2b8ff), .syntax_string = hex(0xa4f0a8),
            .syntax_comment = hex(0xd8d8d8),
            .executable = hex(0x5fa8ff), .static_library = hex(0x4ee0a0), .shared_library = hex(0xffd23f),
            .interface_library = hex(0xc9a0ff), .module_library = hex(0xff7ab8), .unknown = hex(0xc0c0c0),
            .external = hex(0x4dd8e6)},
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

Color node_color(const Palette& palette, const model::Target& target) {
    return target.external ? palette.external : type_color(palette, target.type);
}

}  // namespace agentic_cmake::gui
