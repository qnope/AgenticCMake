#include <expected>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "loader/project_source.h"
#include "loader/remote_url.h"
#include "model/command.h"
#include "model/command_stack.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "settings/theme_setting.h"

#include "gui/edit_actions.h"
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
    const auto text =
        gui::load_error_text("/dev/MyEngine", model::LoadKind::Open, "CMake Error at CMakeLists.txt:2: broken");
    EXPECT_TRUE(text.contains("CMake Error at CMakeLists.txt:2: broken"));
    EXPECT_TRUE(text.contains("/dev/MyEngine"));
    EXPECT_TRUE(text.startsWith("Cannot open the project in /dev/MyEngine"));
}

TEST(MainWindowTest, ReconfigureErrorTextSaysTheProjectCouldNotBeReconfigured) {
    const auto text = gui::load_error_text("/dev/MyEngine", model::LoadKind::Reconfigure,
                                           "CMake Error: No such preset in /dev/MyEngine: \"dev\"");
    EXPECT_TRUE(text.startsWith("Cannot reconfigure the project in /dev/MyEngine"));
    EXPECT_FALSE(text.contains("Cannot open"));
    EXPECT_TRUE(text.contains("No such preset in /dev/MyEngine: \"dev\""));
}

TEST(MainWindowTest, LoadErrorTitleSaysWhetherTheProjectWasOpenedOrReconfigured) {
    EXPECT_EQ(gui::load_error_title(model::LoadKind::Open), QString("Cannot open project"));
    EXPECT_EQ(gui::load_error_title(model::LoadKind::Reconfigure), QString("Cannot reconfigure the project"));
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
    const loader::SourcedProject loaded{.project = project(), .build_folder = "/dev/MyEngine/build"};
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

namespace {

// The files of a small project, read without the disk; a missing file gives an error that names it.
loader::FileReader fake_reader(std::map<std::string, std::string, std::less<>> files) {
    return [files = std::move(files)](std::string_view path) -> std::expected<std::string, std::string> {
        if (const auto file = files.find(path); file != files.end()) {
            return file->second;
        }
        return std::unexpected("cannot read " + std::string(path));
    };
}

}  // namespace

TEST(ReadOnlyOpen, TitleIsTheLocationFollowedByReadOnly) {
    EXPECT_EQ(gui::read_only_title("https://example.com/me/engine"), QString("https://example.com/me/engine (read-only)"));
    EXPECT_EQ(gui::read_only_title("/dev/MyEngine/CMakeLists.txt"), QString("/dev/MyEngine/CMakeLists.txt (read-only)"));
}

TEST(ReadOnlyOpen, LocalPathReadsItsFolder) {
    EXPECT_EQ(gui::reader_choice("/dev/MyEngine/CMakeLists.txt"),
              (gui::ReaderChoice{.kind = gui::ReaderKind::Local, .root = "/dev/MyEngine"}));
}

TEST(ReadOnlyOpen, UrlReadsOverHttpFromItsRootCMakeLists) {
    for (const std::string url : {"https://github.com/me/engine", "http://example.com/engine/CMakeLists.txt"}) {
        EXPECT_EQ(gui::reader_choice(QString::fromStdString(url)),
                  (gui::ReaderChoice{.kind = gui::ReaderKind::Http, .root = loader::root_cmakelists_url(url)}));
    }
}

TEST(ReadOnlyOpen, LocalProjectIsNamedAfterItsFolder) {
    EXPECT_EQ(gui::read_only_project_name("/x/demo/CMakeLists.txt"), "demo");
}

TEST(ReadOnlyOpen, RepositoryUrlIsNamedAfterTheRepository) {
    for (const std::string url : {"https://github.com/fmtlib/fmt", "https://github.com/fmtlib/fmt/",
                                  "https://github.com/fmtlib/fmt.git", "https://github.com/fmtlib/fmt/tree/master",
                                  "https://github.com/fmtlib/fmt/blob/master/CMakeLists.txt?raw=1"}) {
        EXPECT_EQ(gui::read_only_project_name(QString::fromStdString(url)), "fmt") << url;
    }
}

TEST(ReadOnlyOpen, UrlOfASubfolderIsNamedAfterTheSubfolder) {
    EXPECT_EQ(gui::read_only_project_name("https://github.com/o/r/tree/b/sub"), "sub");
    EXPECT_EQ(gui::read_only_project_name("http://example.com/engine/CMakeLists.txt"), "engine");
}

TEST(ReadOnlyOpen, UrlWithNoFolderIsNamedAfterItsHostAndPort) {
    for (const std::string url : {"http://127.0.0.1:8765/", "http://127.0.0.1:8765/CMakeLists.txt"}) {
        EXPECT_EQ(gui::read_only_project_name(QString::fromStdString(url)), "127.0.0.1:8765") << url;
    }
}

TEST(ReadOnlyOpen, LocationWithNoFolderNorHostIsNamedAfterItsWholeText) {
    for (const std::string location : {"http:///CMakeLists.txt", "CMakeLists.txt"}) {
        EXPECT_EQ(gui::read_only_project_name(QString::fromStdString(location)), location) << location;
    }
}

TEST(ReadOnlyOpen, TreeRootRowShowsTheProjectName) {
    const model::ProjectTreeModel tree{model::Project{{model::Directory{.source_path = "."}}, {}},
                                       std::filesystem::path{gui::read_only_project_name("https://github.com/fmtlib/fmt")}};
    EXPECT_EQ(tree.data(tree.index(0, 0), Qt::DisplayRole).toString(), QString("fmt"));
}

TEST(ReadOnlyOpen, WarningListsEachMissingFileWithItsError) {
    const auto text = gui::missing_files_text({{.path = "libs/a/CMakeLists.txt", .error = "HTTP 404"},
                                               {.path = "cmake/b.cmake", .error = "timeout"}});
    const auto lines = text.split('\n', Qt::SkipEmptyParts);
    ASSERT_EQ(lines.size(), 3);
    EXPECT_TRUE(lines[1].contains("libs/a/CMakeLists.txt"));
    EXPECT_TRUE(lines[1].contains("HTTP 404"));
    EXPECT_TRUE(lines[2].contains("cmake/b.cmake"));
    EXPECT_TRUE(lines[2].contains("timeout"));
}

TEST(ReadOnlyOpen, NoMissingFileGivesNoWarning) { EXPECT_TRUE(gui::missing_files_text({}).isEmpty()); }

TEST(ReadOnlyOpen, LoadGivesTheStaticReadersProjectEntriesAndTexts) {
    const std::string root = "project(Engine)\noption(WITH_MATH \"math\" ON)\nadd_subdirectory(libs/math)\n"
                             "add_executable(app main.cpp)\ntarget_link_libraries(app PRIVATE math)\n";
    const std::string math = "add_library(math STATIC math.cpp)\n";
    const auto loaded =
        gui::read_only_source(fake_reader({{"CMakeLists.txt", root}, {"libs/math/CMakeLists.txt", math}}))->load();
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_TRUE(loaded->read_only);
    EXPECT_FALSE(loaded->build_folder.has_value());
    ASSERT_TRUE(loaded->project.find_target("app").has_value());
    EXPECT_EQ(loaded->project.find_target("app")->dependencies, std::vector<std::string>{"math"});
    ASSERT_EQ(loaded->variables.size(), 1u);
    EXPECT_EQ(loaded->variables[0].name, "WITH_MATH");
    EXPECT_EQ(loaded->texts.at("CMakeLists.txt"), root);
    EXPECT_EQ(loaded->texts.at("libs/math/CMakeLists.txt"), math);
}

TEST(ReadOnlyOpen, UnreadableRootGivesAnError) {
    EXPECT_FALSE(gui::read_only_source(fake_reader({}))->load().has_value());
}

namespace {

// Texts that differ from the files of read_files(): a read-only project never reads the disk.
loader::FileTexts read_only_texts() {
    return {{"CMakeLists.txt", "# one\n# two\nadd_executable(app\n    main.cpp)\n"},
            {"libs/math/CMakeLists.txt", "# math\nadd_library(math STATIC math.cpp)\n"}};
}

}  // namespace

TEST(ReadOnlyOpen, DefinitionIsFoundInTheTextsReadNotOnDisk) {
    EXPECT_EQ(gui::read_only_definition_location(project(), read_only_texts(), "app"),
              (FileLocation{"CMakeLists.txt", 3, 4}));
    EXPECT_EQ(gui::read_only_definition_location(project(), read_only_texts(), "math"),
              (FileLocation{"libs/math/CMakeLists.txt", 2, 2}));
    EXPECT_EQ(gui::read_only_definition_location(project(), read_only_texts(), "nope"), std::nullopt);
}

TEST(ReadOnlyOpen, DirectoryShowsTheTextRead) {
    const auto texts = read_only_texts();
    EXPECT_EQ(gui::read_only_text(texts, gui::read_only_directory_location(".").file), texts.at("CMakeLists.txt"));
    EXPECT_EQ(gui::read_only_directory_location("libs/math"), (FileLocation{"libs/math/CMakeLists.txt", 1, 1}));
    EXPECT_EQ(gui::read_only_text(texts, "libs/math/CMakeLists.txt"), texts.at("libs/math/CMakeLists.txt"));
    EXPECT_EQ(gui::read_only_text(texts, "other/CMakeLists.txt"), "");
}

namespace {

// A command that does nothing, named `text`.
class NamedCommand : public model::Command {
public:
    explicit NamedCommand(std::string text) : text_(std::move(text)) {}
    void redo() override {}
    void undo() override {}
    std::string text() const override { return text_; }

private:
    std::string text_;
};

}  // namespace

TEST(EditMenu, NothingToUndoOrRedoDisablesBoth) {
    const model::CommandStack stack;
    const auto actions = gui::edit_actions(stack, false);
    EXPECT_FALSE(actions.undo_enabled);
    EXPECT_FALSE(actions.redo_enabled);
    EXPECT_EQ(actions.undo_text, QString("&Undo"));
    EXPECT_EQ(actions.redo_text, QString("&Redo"));
}

TEST(EditMenu, UndoNamesTheLastDoneCommand) {
    model::CommandStack stack;
    stack.push(std::make_unique<NamedCommand>("New target"));
    const auto actions = gui::edit_actions(stack, false);
    EXPECT_TRUE(actions.undo_enabled);
    EXPECT_EQ(actions.undo_text, QString("&Undo New target"));
    EXPECT_FALSE(actions.redo_enabled);
}

TEST(EditMenu, RedoNamesTheLastUndoneCommand) {
    model::CommandStack stack;
    stack.push(std::make_unique<NamedCommand>("New target"));
    stack.push(std::make_unique<NamedCommand>("Delete target"));
    stack.undo();
    const auto actions = gui::edit_actions(stack, false);
    EXPECT_EQ(actions.undo_text, QString("&Undo New target"));
    EXPECT_TRUE(actions.redo_enabled);
    EXPECT_EQ(actions.redo_text, QString("&Redo Delete target"));
}

TEST(EditMenu, ReadOnlyDisablesUndoAndRedo) {
    model::CommandStack stack;
    stack.push(std::make_unique<NamedCommand>("New target"));
    stack.push(std::make_unique<NamedCommand>("Delete target"));
    stack.undo();
    const auto actions = gui::edit_actions(stack, true);
    EXPECT_FALSE(actions.undo_enabled);
    EXPECT_FALSE(actions.redo_enabled);
}
