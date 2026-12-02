#include <gtest/gtest.h>

#include <QString>

import std;
import agentic_cmake.model.project;
import agentic_cmake.gui.main_window;

using namespace agentic_cmake;
using gui::FileLocation;

namespace {

model::Project project() {
    return model::Project{
        {model::Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
         model::Directory{.source_path = "libs/math", .parent = 0, .targets = {"math"}}},
        {model::Target{.name = "app", .type = model::TargetType::Executable, .directory = 0,
                       .dependencies = {"math"}, .definition_file = "CMakeLists.txt", .definition_line = 3},
         model::Target{.name = "math", .type = model::TargetType::StaticLibrary, .directory = 1,
                       .definition_file = "libs/math/CMakeLists.txt", .definition_line = 2}}};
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
              (FileLocation{"/dev/MyEngine/libs/math/CMakeLists.txt", 1}));
}

TEST(MainWindowTest, SelectingATargetShowsItsDefinitionLine) {
    EXPECT_EQ(gui::definition_location(project(), "/dev/MyEngine", "math"),
              (FileLocation{"/dev/MyEngine/libs/math/CMakeLists.txt", 2}));
    EXPECT_EQ(gui::definition_location(project(), "/dev/MyEngine", "app"),
              (FileLocation{"/dev/MyEngine/CMakeLists.txt", 3}));
}

TEST(MainWindowTest, AnUnknownTargetHasNoLocation) {
    EXPECT_EQ(gui::definition_location(project(), "/dev/MyEngine", "nope"), std::nullopt);
}
