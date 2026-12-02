#pragma once

#include <string>
#include <string_view>

#include "settings/fwd_decls.h"

// The palette the user picked, kept in the user settings.
namespace agentic_cmake::settings {

// The saved palette id, or "dark" when none is saved.
std::string read_theme_id(const QSettings& settings);

void write_theme_id(QSettings& settings, std::string_view id);

}  // namespace agentic_cmake::settings
