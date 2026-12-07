#include <expected>
#include <optional>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/configure_command.h"
#include "gui/main_window.h"
#include "loader/project_loader.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;

namespace {

namespace fs = std::filesystem;

// A writer that writes nothing and records what it was asked to write.
struct RecordingWriter {
    std::string* name;
    fs::path* parent;

    std::expected<void, std::string> operator()(std::string_view project_name, const fs::path& parent_folder) const {
        *name = project_name;
        *parent = parent_folder;
        return {};
    }
};

std::expected<void, std::string> failing_writer(std::string_view, const fs::path&) {
    return std::unexpected("Cannot write /dev/projects/App/CMakeLists.txt: Permission denied");
}

// An empty folder of its own for the running test.
fs::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "new_project_opening_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

}  // namespace

TEST(NewProjectOpening, WrittenProjectIsOpenedFromItsFolderWithTheBuildFolderInside) {
    std::string name;
    fs::path parent;
    const auto opening = gui::create_new_project("App", "/dev/projects", RecordingWriter{&name, &parent});
    ASSERT_TRUE(opening.has_value()) << opening.error();
    EXPECT_EQ(name, "App");
    EXPECT_EQ(parent, "/dev/projects");
    EXPECT_EQ(opening->source, fs::path("/dev/projects/App"));
    // No build folder yet: like File > Open of a source folder without one, the loader configures <source>/build.
    EXPECT_EQ(opening->build, std::nullopt);
}

TEST(NewProjectOpening, WriteFailureOpensNothingAndGivesTheError) {
    const auto opening = gui::create_new_project("App", "/dev/projects", failing_writer);
    ASSERT_FALSE(opening.has_value());
    EXPECT_EQ(opening.error(), "Cannot write /dev/projects/App/CMakeLists.txt: Permission denied");
}

TEST(NewProjectOpening, TheWriterOfTheToolsRefusesABadNameWithTheMessageOfTheTools) {
    tool::ProjectTools tools{{}};
    const auto expected = tools.new_project("bad name", "/dev/projects");
    ASSERT_FALSE(expected.has_value());

    const auto opening = gui::create_new_project("bad name", "/dev/projects", gui::new_project_writer(tools));

    ASSERT_FALSE(opening.has_value());
    EXPECT_EQ(opening.error(), expected.error());
}

TEST(NewProjectOpening, ErrorTextNamesTheFolderAndTheError) {
    const auto text = gui::new_project_error_text("/dev/projects/App", "Permission denied");
    EXPECT_TRUE(text.contains("/dev/projects/App"));
    EXPECT_TRUE(text.contains("Permission denied"));
}

TEST(NewProjectOpeningDisk, WrittenProjectIsConfiguredIntoTheBuildFolderInsideIt) {
    const auto parent = test_folder();
    tool::ProjectTools tools{{}};
    const auto opening = gui::create_new_project("My_App", parent, gui::new_project_writer(tools));
    ASSERT_TRUE(opening.has_value()) << opening.error();
    std::vector<std::string> arguments;
    const auto record = [&arguments](const cmake::ConfigureCommand& command) -> std::expected<std::string, std::string> {
        arguments = command.arguments;
        return std::unexpected("not run");
    };
    const auto loaded = loader::load_project(opening->source, opening->build, record);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().message, "not run");
    const auto folder = parent / "My_App";
    EXPECT_EQ(arguments, (std::vector<std::string>{"-S", folder.string(), "-B", (folder / "build").string()}));
}
