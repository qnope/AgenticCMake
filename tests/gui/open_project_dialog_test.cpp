#include <gtest/gtest.h>

#include "temp_folder.h"
#include "gui/build_folder_filter.h"
#include "gui/open_project_dialog.h"

using namespace agentic_cmake::gui;

namespace {

namespace fs = std::filesystem;

fs::path test_dir() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = agentic_cmake::tests::process_temp_folder() / "open_project_dialog_test" / info->name();
    fs::remove_all(dir);
    fs::create_directories(dir / "source");
    std::ofstream(dir / "source" / "CMakeLists.txt") << "project(x)\n";
    return fs::canonical(dir);
}

void write_cache(const fs::path& build, const fs::path& home) {
    fs::create_directories(build);
    std::ofstream(build / "CMakeCache.txt") << "CMAKE_HOME_DIRECTORY:INTERNAL=" << home.generic_string() << "\n";
}

QString text_of(const fs::path& path) { return QString::fromStdString(path.string()); }

}  // namespace

TEST(OpenProjectDialog, EmptyCMakeListsPathDisablesOk) {
    EXPECT_FALSE(open_project_check("", "").ok);
}

TEST(OpenProjectDialog, MissingCMakeListsPathDisablesOk) {
    const auto dir = test_dir();
    EXPECT_FALSE(open_project_check(text_of(dir / "missing" / "CMakeLists.txt"), "").ok);
    EXPECT_EQ(prefilled_build_folder(text_of(dir / "missing" / "CMakeLists.txt")), std::nullopt);
}

TEST(OpenProjectDialog, ValidDefaultBuildFolderIsPrefilled) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "source");
    const auto cmake_lists = text_of(dir / "source" / "CMakeLists.txt");
    const auto build = prefilled_build_folder(cmake_lists);
    EXPECT_EQ(build, text_of(dir / "source" / "build"));
    EXPECT_TRUE(open_project_check(cmake_lists, build.value_or("")).ok);
}

TEST(OpenProjectDialog, NoDefaultBuildFolderLeavesFieldEmpty) {
    const auto dir = test_dir();
    const auto cmake_lists = text_of(dir / "source" / "CMakeLists.txt");
    EXPECT_EQ(prefilled_build_folder(cmake_lists), QString{});
    EXPECT_TRUE(open_project_check(cmake_lists, "").ok);
}

TEST(OpenProjectDialog, BuildFolderWithoutCacheDisablesOkWithMessage) {
    const auto dir = test_dir();
    fs::create_directories(dir / "empty");
    const auto check = open_project_check(text_of(dir / "source" / "CMakeLists.txt"), text_of(dir / "empty"));
    EXPECT_FALSE(check.ok);
    EXPECT_TRUE(check.message.contains("CMakeCache.txt"));
}

TEST(OpenProjectDialog, BuildFolderOfAnotherProjectDisablesOkWithReason) {
    const auto dir = test_dir();
    write_cache(dir / "other_build", dir / "other");
    const auto check = open_project_check(text_of(dir / "source" / "CMakeLists.txt"), text_of(dir / "other_build"));
    EXPECT_FALSE(check.ok);
    EXPECT_TRUE(check.message.contains("another source"));
}

TEST(OpenProjectDialog, ClearedBuildFolderIsAccepted) {
    const auto dir = test_dir();
    const auto check = open_project_check(text_of(dir / "source" / "CMakeLists.txt"), "  ");
    EXPECT_TRUE(check.ok);
    EXPECT_TRUE(check.message.isEmpty());
    EXPECT_EQ(parse_build_folder("  "), std::nullopt);
}

TEST(OpenProjectDialog, BuildFolderTextIsThePath) {
    EXPECT_EQ(parse_build_folder("/a/build"), std::optional<fs::path>("/a/build"));
}

TEST(OpenProjectDialog, BrowseDialogsAreNotNative) {
    EXPECT_TRUE(browse_dialog_options().testFlag(QFileDialog::DontUseNativeDialog));
}

TEST(OpenProjectDialog, BuildFolderGivesTheCMakeListsOfItsSource) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    EXPECT_EQ(cmake_lists_of_build_folder(text_of(dir / "build")), text_of(dir / "source" / "CMakeLists.txt"));
}

TEST(OpenProjectDialog, FolderWithoutCacheGivesNoCMakeLists) {
    const auto dir = test_dir();
    EXPECT_EQ(cmake_lists_of_build_folder(text_of(dir / "source")), std::nullopt);
}
