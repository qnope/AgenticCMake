#include <gtest/gtest.h>

#include <QSettings>
#include <QTemporaryDir>

import std;
import agentic_cmake.settings.theme_setting;

using namespace agentic_cmake;

namespace {

QString settings_file(const QTemporaryDir& dir) { return dir.filePath("settings.ini"); }

}  // namespace

TEST(ThemeSetting, ReadsTheSavedPaletteId) {
    QTemporaryDir dir;
    QSettings settings(settings_file(dir), QSettings::IniFormat);
    settings::write_theme_id(settings, "light");
    EXPECT_EQ(settings::read_theme_id(settings), "light");
}

TEST(ThemeSetting, ReadsDarkWhenNothingIsSaved) {
    QTemporaryDir dir;
    QSettings settings(settings_file(dir), QSettings::IniFormat);
    EXPECT_EQ(settings::read_theme_id(settings), "dark");
}

TEST(ThemeSetting, SavedIdSurvivesANewSettingsObject) {
    QTemporaryDir dir;
    {
        QSettings settings(settings_file(dir), QSettings::IniFormat);
        settings::write_theme_id(settings, "high-contrast");
    }
    QSettings reopened(settings_file(dir), QSettings::IniFormat);
    EXPECT_EQ(settings::read_theme_id(reopened), "high-contrast");
}
