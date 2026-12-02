#include "settings/theme_setting.h"

#include <QSettings>
#include <QString>

namespace agentic_cmake::settings {

namespace {

constexpr auto ThemeKey = "appearance/theme";
constexpr auto DefaultThemeId = "dark";

}  // namespace

std::string read_theme_id(const QSettings& settings) {
    return settings.value(ThemeKey, QString(DefaultThemeId)).toString().toStdString();
}

void write_theme_id(QSettings& settings, std::string_view id) {
    settings.setValue(ThemeKey, QString::fromUtf8(id.data(), static_cast<qsizetype>(id.size())));
    settings.sync();
}

}  // namespace agentic_cmake::settings
