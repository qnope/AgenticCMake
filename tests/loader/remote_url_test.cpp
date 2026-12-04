#include <gtest/gtest.h>

#include <string>

#include "loader/remote_url.h"

namespace agentic_cmake::loader {
namespace {

constexpr auto GithubRaw = "https://raw.githubusercontent.com/o/r/";
constexpr auto GitlabRaw = "https://gitlab.com/g/p/-/raw/";

TEST(RemoteUrl, GithubRepositoryGivesRootOfHead) {
    EXPECT_EQ(root_cmakelists_url("https://github.com/o/r"), std::string{GithubRaw} + "HEAD/CMakeLists.txt");
    EXPECT_EQ(root_cmakelists_url("https://github.com/o/r/"), std::string{GithubRaw} + "HEAD/CMakeLists.txt");
}

TEST(RemoteUrl, GithubTreeGivesCMakeListsOfTheFolder) {
    EXPECT_EQ(root_cmakelists_url("https://github.com/o/r/tree/b/sub"),
              std::string{GithubRaw} + "b/sub/CMakeLists.txt");
}

TEST(RemoteUrl, GithubBlobGivesTheRawFile) {
    EXPECT_EQ(root_cmakelists_url("https://github.com/o/r/blob/b/sub/CMakeLists.txt"),
              std::string{GithubRaw} + "b/sub/CMakeLists.txt");
}

TEST(RemoteUrl, GitlabShapesGiveRawUrls) {
    EXPECT_EQ(root_cmakelists_url("https://gitlab.com/g/p"), std::string{GitlabRaw} + "HEAD/CMakeLists.txt");
    EXPECT_EQ(root_cmakelists_url("https://gitlab.com/g/p/-/tree/b/sub"),
              std::string{GitlabRaw} + "b/sub/CMakeLists.txt");
    EXPECT_EQ(root_cmakelists_url("https://gitlab.com/g/p/-/blob/b/sub/CMakeLists.txt"),
              std::string{GitlabRaw} + "b/sub/CMakeLists.txt");
}

TEST(RemoteUrl, OtherUrlEndingWithCMakeListsIsKept) {
    EXPECT_EQ(root_cmakelists_url("https://example.com/x/CMakeLists.txt"), "https://example.com/x/CMakeLists.txt");
}

TEST(RemoteUrl, OtherUrlEndingWithSlashGetsCMakeListsAppended) {
    EXPECT_EQ(root_cmakelists_url("https://example.com/x/"), "https://example.com/x/CMakeLists.txt");
}

TEST(RemoteUrl, RelativePathGivesTheFileNextToTheRoot) {
    const auto root = root_cmakelists_url("https://github.com/o/r/tree/b/sub");
    EXPECT_EQ(file_url(root, "lib/CMakeLists.txt"),
              std::string{GithubRaw} + "b/sub/lib/CMakeLists.txt");
    EXPECT_EQ(file_url(root, "cmake/w.cmake"), std::string{GithubRaw} + "b/sub/cmake/w.cmake");
}

TEST(RemoteUrl, RelativePathIsNormalized) {
    const auto root = std::string{GithubRaw} + "b/CMakeLists.txt";
    EXPECT_EQ(file_url(root, "a/../b/CMakeLists.txt"), std::string{GithubRaw} + "b/b/CMakeLists.txt");
}

TEST(RemoteUrl, PathLeavingTheRootGivesAnError) {
    const auto root = std::string{GithubRaw} + "b/CMakeLists.txt";
    const auto url = file_url(root, "../x");
    ASSERT_FALSE(url.has_value());
    EXPECT_NE(url.error().find("../x"), std::string::npos);
}

}  // namespace
}  // namespace agentic_cmake::loader
