module;

#include <QSettings>
#include <QString>

// The palette the user picked, kept in the user settings.
export module agentic_cmake.settings.theme_setting;

import std;

namespace {

constexpr auto ThemeKey = "appearance/theme";
constexpr auto DefaultThemeId = "dark";

}  // namespace

export namespace agentic_cmake::settings {

// The saved palette id, or "dark" when none is saved.
std::string read_theme_id(const QSettings& settings) {
    return settings.value(ThemeKey, QString(DefaultThemeId)).toString().toStdString();
}

void write_theme_id(QSettings& settings, std::string_view id) {
    settings.setValue(ThemeKey, QString::fromUtf8(id.data(), static_cast<qsizetype>(id.size())));
    settings.sync();
}

}  // namespace agentic_cmake::settings
