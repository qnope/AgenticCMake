#include <QSettings>
#include <QString>
#include <filesystem>
#include <gtest/gtest.h>

#include "settings/theme_setting.h"
#include "temp_folder.h"

using namespace agentic_cmake;

namespace {

// The settings.ini of the current test, in an empty folder of its own under process_temp_folder().
QString settings_file() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = tests::process_temp_folder() / "theme_setting_test" / info->name();
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return QString::fromStdString((dir / "settings.ini").string());
}

}  // namespace

TEST(ThemeSetting, ReadsTheSavedPaletteId) {
    QSettings settings(settings_file(), QSettings::IniFormat);
    settings::write_theme_id(settings, "light");
    EXPECT_EQ(settings::read_theme_id(settings), "light");
}

TEST(ThemeSetting, ReadsDarkWhenNothingIsSaved) {
    QSettings settings(settings_file(), QSettings::IniFormat);
    EXPECT_EQ(settings::read_theme_id(settings), "dark");
}

TEST(ThemeSetting, SavedIdSurvivesANewSettingsObject) {
    const auto file = settings_file();
    {
        QSettings settings(file, QSettings::IniFormat);
        settings::write_theme_id(settings, "high-contrast");
    }
    QSettings reopened(file, QSettings::IniFormat);
    EXPECT_EQ(settings::read_theme_id(reopened), "high-contrast");
}
