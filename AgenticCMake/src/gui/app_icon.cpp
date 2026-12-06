#include "gui/app_icon.h"

#include <array>

#include <QIcon>
#include <QSize>

namespace agentic_cmake::gui {

std::vector<AppIconFile> app_icon_files() {
    constexpr auto sizes = std::array{16, 24, 32, 48, 64, 128, 256, 512};
    std::vector<AppIconFile> files;
    for (const int size : sizes) {
        files.push_back({.size = size, .path = QString(":/logo/agentic_cmake_%1.png").arg(size)});
    }
    return files;
}

QIcon app_icon() {
    QIcon icon;
    for (const auto& file : app_icon_files()) {
        icon.addFile(file.path, QSize(file.size, file.size));
    }
    return icon;
}

}  // namespace agentic_cmake::gui
