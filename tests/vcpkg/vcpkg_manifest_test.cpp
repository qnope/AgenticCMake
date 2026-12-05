#include "vcpkg/vcpkg_manifest.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

namespace {

// The vcpkg.json of this repository.
const std::string RepositoryManifest = R"({
  "name": "agentic-cmake",
  "version-string": "0.1.0",
  "builtin-baseline": "93ad765c7b66ab9ce97469ec23a90b15c3a14ee5",
  "dependencies": [
    "gtest",
    "nlohmann-json"
  ]
}
)";

} // namespace

TEST(VcpkgManifest, AddingAPortAppendsItToTheDependencies) {
    const std::string expected = R"({
  "name": "agentic-cmake",
  "version-string": "0.1.0",
  "builtin-baseline": "93ad765c7b66ab9ce97469ec23a90b15c3a14ee5",
  "dependencies": [
    "gtest",
    "nlohmann-json",
    "fmt"
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port(RepositoryManifest, "fmt"), expected);
}

TEST(VcpkgManifest, AddingAPortAlreadyListedChangesNothing) {
    EXPECT_EQ(vcpkg::add_port(RepositoryManifest, "gtest"), RepositoryManifest);
}

TEST(VcpkgManifest, AddingAPortTwiceListsItOnce) {
    const std::string once = vcpkg::add_port(RepositoryManifest, "fmt").value();
    EXPECT_EQ(vcpkg::add_port(once, "fmt"), once);
}

TEST(VcpkgManifest, AnObjectEntryWithTheNameCountsAsThePort) {
    const std::string manifest = R"({
  "dependencies": [
    {
      "name": "fmt",
      "features": [
        "std"
      ]
    }
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port(manifest, "fmt"), manifest);
}

TEST(VcpkgManifest, MissingDependenciesAreCreatedAfterTheOtherKeys) {
    const std::string manifest = R"({"version-string": "1.0", "name": "app"})";
    const std::string expected = R"({
  "version-string": "1.0",
  "name": "app",
  "dependencies": [
    "fmt"
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port(manifest, "fmt"), expected);
}

TEST(VcpkgManifest, AnEmptyTextGivesOnlyThePort) {
    const std::string expected = R"({
  "dependencies": [
    "fmt"
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port("", "fmt"), expected);
}

TEST(VcpkgManifest, TheOutputIsIndentedByTwoSpacesAndEndsWithANewline) {
    const std::string compact = R"({"name":"app","dependencies":["gtest"],"zeta":{"b":1,"a":2}})";
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "gtest",
    "fmt"
  ],
  "zeta": {
    "b": 1,
    "a": 2
  }
}
)";
    EXPECT_EQ(vcpkg::add_port(compact, "fmt"), expected);
}

TEST(VcpkgManifest, RemovingAPortGivesTheOriginalBack) {
    const std::string added = vcpkg::add_port(RepositoryManifest, "fmt").value();
    EXPECT_EQ(vcpkg::remove_port(added, "fmt"), RepositoryManifest);
}

TEST(VcpkgManifest, RemovingAPortRemovesItsStringAndObjectEntriesAndKeepsTheOthers) {
    const std::string manifest = R"({"dependencies": ["fmt", "gtest", {"name": "fmt", "features": ["std"]},
        {"name": "zlib"}]})";
    const std::string expected = R"({
  "dependencies": [
    "gtest",
    {
      "name": "zlib"
    }
  ]
}
)";
    EXPECT_EQ(vcpkg::remove_port(manifest, "fmt"), expected);
}

namespace {

constexpr std::string_view BrokenManifest = R"({"name": "x", "dependencies": [)";

// Checks that `result` is an error whose message contains `phrase`.
void expect_error(const vcpkg::ManifestResult& result, std::string_view phrase) {
    ASSERT_FALSE(result.has_value()) << *result;
    EXPECT_NE(result.error().find(phrase), std::string::npos) << result.error();
}

} // namespace

TEST(VcpkgManifest, AddingAPortToInvalidJsonReportsIt) {
    expect_error(vcpkg::add_port(BrokenManifest, "fmt"), "not valid JSON");
}

TEST(VcpkgManifest, RemovingAPortFromInvalidJsonReportsIt) {
    expect_error(vcpkg::remove_port(BrokenManifest, "fmt"), "not valid JSON");
}

TEST(VcpkgManifest, AddingAPortToANonObjectRootReportsIt) {
    expect_error(vcpkg::add_port("[]", "fmt"), "root is not an object");
}

TEST(VcpkgManifest, RemovingAPortFromANonObjectRootReportsIt) {
    expect_error(vcpkg::remove_port("[]", "fmt"), "root is not an object");
}

TEST(VcpkgManifest, AddingAPortWhenDependenciesIsNotAnArrayReportsIt) {
    expect_error(vcpkg::add_port(R"({"dependencies": "fmt"})", "zlib"), "\"dependencies\" is not an array");
}

TEST(VcpkgManifest, RemovingAPortWhenDependenciesIsNotAnArrayReportsIt) {
    expect_error(vcpkg::remove_port(R"({"dependencies": {"name": "fmt"}})", "fmt"), "\"dependencies\" is not an array");
}

TEST(VcpkgManifest, RemovingAPortFromAManifestWithoutDependenciesKeepsItsKeys) {
    const std::string manifest = R"({
  "name": "app"
}
)";
    EXPECT_EQ(vcpkg::remove_port(manifest, "fmt"), manifest);
}
