#include <gtest/gtest.h>

#include "temp_folder.h"
#include "gui/build_folder_filter.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::gui::build_folder_choice;
using agentic_cmake::gui::FolderChoice;

fs::path test_dir() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = agentic_cmake::tests::process_temp_folder() / "build_folder_filter_test" / info->name();
    fs::remove_all(dir);
    fs::create_directories(dir / "source");
    return fs::canonical(dir);
}

void write_cache(const fs::path& build, const fs::path& home) {
    fs::create_directories(build);
    std::ofstream(build / "CMakeCache.txt") << "CMAKE_HOME_DIRECTORY:INTERNAL=" << home.generic_string() << "\n";
}

}  // namespace

TEST(BuildFolderFilter, ValidBuildFolderOfTheSourceIsSelectable) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    EXPECT_EQ(build_folder_choice(dir / "build", dir / "source"), FolderChoice::Selectable);
}

TEST(BuildFolderFilter, BuildFolderOfAnotherSourceIsRejected) {
    const auto dir = test_dir();
    fs::create_directories(dir / "other");
    write_cache(dir / "build", dir / "other");
    EXPECT_EQ(build_folder_choice(dir / "build", dir / "source"), FolderChoice::Rejected);
}

TEST(BuildFolderFilter, PlainFolderIsBrowsableButNotSelectable) {
    const auto dir = test_dir();
    fs::create_directories(dir / "plain");
    EXPECT_EQ(build_folder_choice(dir / "plain", dir / "source"), FolderChoice::BrowseOnly);
}

TEST(BuildFolderFilter, AnyBuildFolderIsSelectableWithoutSource) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    EXPECT_EQ(build_folder_choice(dir / "build", {}), FolderChoice::Selectable);
}
