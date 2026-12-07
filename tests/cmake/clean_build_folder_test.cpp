#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "cmake/clean_build_folder.h"
#include "temp_folder.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::clean_build_folder;

fs::path fresh_folder(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "clean_build_folder_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

void write_file(const fs::path& path) {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << "content\n";
}

TEST(CleanBuildFolder, RemovesConfiguredFolderEntirely) {
    const auto root = fresh_folder("configured");
    const auto source = root / "source";
    const auto build = root / "build";
    write_file(source / "CMakeLists.txt");
    write_file(build / "CMakeCache.txt");
    write_file(build / "CMakeFiles" / "deep" / "file.txt");
    ASSERT_TRUE(clean_build_folder(build, source).has_value());
    EXPECT_FALSE(fs::exists(build));
    EXPECT_TRUE(fs::exists(source / "CMakeLists.txt"));
}

void expect_refused(const fs::path& build, const fs::path& source, const fs::path& kept) {
    const auto result = clean_build_folder(build, source);
    ASSERT_FALSE(result.has_value()) << build;
    EXPECT_NE(result.error().find(build.string()), std::string::npos) << result.error();
    EXPECT_TRUE(fs::exists(kept)) << kept;
}

TEST(CleanBuildFolder, RefusesSourceFolderAndItsParents) {
    const auto root = fresh_folder("source_or_parent");
    const auto source = root / "project";
    write_file(source / "CMakeLists.txt");
    write_file(source / "CMakeCache.txt");
    write_file(root / "CMakeCache.txt");
    fs::create_directories(source / "sub");
    expect_refused(source, source, source / "CMakeCache.txt");
    expect_refused(root, source, source / "CMakeLists.txt");
    expect_refused(source / "sub" / "..", source, source / "CMakeLists.txt");
}

TEST(CleanBuildFolder, RefusesNonEmptyFolderWithoutCache) {
    const auto root = fresh_folder("no_cache");
    const auto source = root / "source";
    const auto build = root / "documents";
    write_file(source / "CMakeLists.txt");
    write_file(build / "precious.txt");
    expect_refused(build, source, build / "precious.txt");
}

TEST(CleanBuildFolder, MissingFolderSucceedsAndCreatesNothing) {
    const auto root = fresh_folder("missing");
    const auto build = root / "build";
    ASSERT_TRUE(clean_build_folder(build, root / "source").has_value());
    EXPECT_FALSE(fs::exists(build));
    EXPECT_FALSE(fs::exists(root / "source"));
}

}  // namespace
