#pragma once

// The logo of the application, as its window icon.
#include <vector>

#include <QString>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// One rendering of the logo: a square PNG of size x size pixels, as a Qt resource.
struct AppIconFile {
    int size = 0;
    QString path;
};

// The renderings of the logo, smallest first.
std::vector<AppIconFile> app_icon_files();

// The window icon of the application, made of every file of app_icon_files().
QIcon app_icon();

}  // namespace agentic_cmake::gui
