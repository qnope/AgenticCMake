#include <filesystem>
#include <string>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "model/project.h"
#include "settings/theme_setting.h"

#include "gui/main_window.h"
#include "gui/palette.h"

using namespace agentic_cmake;
using gui::FileLocation;

namespace {

model::Project project(int app_line = 3) {
    return model::Project{
        {model::Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
         model::Directory{.source_path = "libs/math", .parent = 0, .targets = {"math"}}},
        {model::Target{.name = "app", .type = model::TargetType::Executable, .directory = 0,
                       .dependencies = {"math"}, .definition_file = "CMakeLists.txt", .definition_line = app_line},
         model::Target{.name = "math", .type = model::TargetType::StaticLibrary, .directory = 1,
                       .definition_file = "libs/math/CMakeLists.txt", .definition_line = 2}}};
}

// The text of the CMakeLists.txt files of project(), without the disk.
std::string read_files(const std::filesystem::path& file) {
    if (file == "/dev/MyEngine/CMakeLists.txt") {
        return "project(MyEngine)\n"
               "add_subdirectory(libs/math)\n"
               "add_executable(app\n"
               "    main.cpp\n"
               "    \")\")\n"
               "target_link_libraries(app PRIVATE math)\n";
    }
    if (file == "/dev/MyEngine/libs/math/CMakeLists.txt") {
        return "# math\nadd_library(math STATIC math.cpp)\n";
    }
    return {};
}

}  // namespace

TEST(MainWindowTest, TitleNamesTheSourceFolder) {
    EXPECT_TRUE(gui::window_title("/dev/MyEngine").contains("MyEngine"));
}

TEST(MainWindowTest, LoadErrorTextHasTheCMakeError) {
    const auto text = gui::load_error_text("/dev/MyEngine", "CMake Error at CMakeLists.txt:2: broken");
    EXPECT_TRUE(text.contains("CMake Error at CMakeLists.txt:2: broken"));
    EXPECT_TRUE(text.contains("/dev/MyEngine"));
}

TEST(MainWindowTest, SelectingADirectoryShowsItsCMakeListsFromTheTop) {
    EXPECT_EQ(gui::directory_location("/dev/MyEngine", "libs/math"),
              (FileLocation{"/dev/MyEngine/libs/math/CMakeLists.txt", 1, 1}));
}

TEST(MainWindow, DefinitionLocationGivesFirstAndLastLine) {
    const auto location = gui::definition_location(project(), "/dev/MyEngine", "app", read_files);
    EXPECT_EQ(location, (FileLocation{"/dev/MyEngine/CMakeLists.txt", 3, 5}));
    EXPECT_EQ(gui::definition_location(project(), "/dev/MyEngine", "math", read_files),
              (FileLocation{"/dev/MyEngine/libs/math/CMakeLists.txt", 2, 2}));
}

TEST(MainWindow, DefinitionWithoutLineHasNoHighlight) {
    EXPECT_EQ(gui::definition_location(project(0), "/dev/MyEngine", "app", read_files),
              (FileLocation{"/dev/MyEngine/CMakeLists.txt", 0, 0}));
}

TEST(MainWindow, UnknownTargetHasNoLocation) {
    EXPECT_EQ(gui::definition_location(project(), "/dev/MyEngine", "nope", read_files), std::nullopt);
}

TEST(MainWindowTest, ReconfigureRequestKeepsSourceBuildAndChanges) {
    const std::vector<cmake::CacheEntry> changes{{.name = "A", .type = "BOOL", .value = "ON"},
                                                 {.name = "B", .type = "STRING", .value = "a b"}};
    const auto request = gui::reconfigure_request("/dev/MyEngine", "/dev/MyEngine/build", changes);
    EXPECT_EQ(request.source, "/dev/MyEngine");
    EXPECT_EQ(request.build, "/dev/MyEngine/build");
    ASSERT_EQ(request.changes.size(), 2u);
    EXPECT_EQ(request.changes[0].name, "A");
    EXPECT_EQ(request.changes[0].value, "ON");
    EXPECT_EQ(request.changes[1].name, "B");
    EXPECT_EQ(request.changes[1].value, "a b");
}

TEST(MainWindowTest, PendingChangesAreKeptOnlyWhenTheReconfigureFails) {
    EXPECT_TRUE(gui::keeps_pending_changes(gui::LoadResult(std::unexpected("CMake Error"))));
    const loader::LoadedProject loaded{.project = project(), .cache = {}, .build_folder = "/dev/MyEngine/build"};
    EXPECT_FALSE(gui::keeps_pending_changes(gui::LoadResult(loaded)));
}

TEST(ThemeMenu, ListsTheThreePalettesExclusiveWithTheCurrentChecked) {
    const auto menu = gui::theme_menu("light");
    EXPECT_TRUE(menu.exclusive);
    ASSERT_EQ(menu.entries.size(), 3u);
    EXPECT_EQ(menu.entries[0].id, "dark");
    EXPECT_EQ(menu.entries[1].id, "light");
    EXPECT_EQ(menu.entries[2].id, "high-contrast");
    EXPECT_EQ(menu.entries[1].name, QString("Light"));
    EXPECT_FALSE(menu.entries[0].checked);
    EXPECT_TRUE(menu.entries[1].checked);
    EXPECT_FALSE(menu.entries[2].checked);
}

TEST(ThemeChoice, ReturnsThePaletteAndSavesItsId) {
    QTemporaryDir dir;
    QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
    const auto palette = gui::choose_palette(settings, "light");
    EXPECT_EQ(palette.id, "light");
    EXPECT_EQ(settings::read_theme_id(settings), "light");
}

TEST(ThemeChoice, StartupPaletteIsTheSavedOne) {
    QTemporaryDir dir;
    QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
    settings::write_theme_id(settings, "high-contrast");
    EXPECT_EQ(gui::startup_palette(settings).id, "high-contrast");
}

TEST(ThemeChoice, StartupPaletteIsDarkWithoutSavedId) {
    QTemporaryDir dir;
    QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
    EXPECT_EQ(gui::startup_palette(settings).id, "dark");
}
