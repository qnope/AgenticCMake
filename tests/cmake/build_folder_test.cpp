#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/build_folder.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::check_build_folder;
using agentic_cmake::cmake::default_build_folder;

fs::path test_dir() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = agentic_cmake::tests::process_temp_folder() / "build_folder_test" / info->name();
    fs::remove_all(dir);
    fs::create_directories(dir / "source");
    return fs::canonical(dir);
}

void write_cache(const fs::path& build, const fs::path& home) {
    fs::create_directories(build);
    std::ofstream(build / "CMakeCache.txt") << "CMAKE_HOME_DIRECTORY:INTERNAL=" << home.generic_string() << "\n";
}

TEST(BuildFolder, ValidWhenCacheHomeIsTheSource) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    EXPECT_TRUE(check_build_folder(dir / "build", dir / "source").has_value());
}

TEST(BuildFolder, ValidWithTrailingSlashOnSource) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    EXPECT_TRUE(check_build_folder(dir / "build", fs::path((dir / "source").string() + "/")).has_value());
}

TEST(BuildFolder, ValidWithSourceThroughSymlink) {
    const auto dir = test_dir();
    write_cache(dir / "build", dir / "source");
    fs::create_directory_symlink(dir / "source", dir / "link");
    EXPECT_TRUE(check_build_folder(dir / "build", dir / "link").has_value());
}

TEST(BuildFolder, InvalidWithoutCache) {
    const auto dir = test_dir();
    fs::create_directories(dir / "build");
    const auto result = check_build_folder(dir / "build", dir / "source");
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("no CMakeCache.txt"), std::string::npos);
    EXPECT_NE(result.error().find((dir / "build").string()), std::string::npos);
}

TEST(BuildFolder, InvalidWhenCacheHomeIsAnotherSource) {
    const auto dir = test_dir();
    fs::create_directories(dir / "other");
    write_cache(dir / "build", dir / "other");
    const auto result = check_build_folder(dir / "build", dir / "source");
    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find((dir / "other").generic_string()), std::string::npos);
}

TEST(BuildFolder, DefaultIsSourceBuildWhenValid) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "source");
    EXPECT_EQ(default_build_folder(dir / "source"), std::optional(dir / "source" / "build"));
}

TEST(BuildFolder, NoDefaultWhenSourceBuildIsMissing) {
    const auto dir = test_dir();
    EXPECT_EQ(default_build_folder(dir / "source"), std::nullopt);
}

TEST(BuildFolder, NoDefaultWhenSourceBuildIsInvalid) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "elsewhere");
    EXPECT_EQ(default_build_folder(dir / "source"), std::nullopt);
}

} // namespace
