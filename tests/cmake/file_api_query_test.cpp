#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "temp_folder.h"
#include "cmake/file_api_query.h"

namespace {

namespace fs = std::filesystem;

fs::path fresh_build(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "query_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

void expect_codemodel_query(const fs::path& build) {
    const auto folder = build / ".cmake/api/v1/query/client-agentic-cmake";
    ASSERT_TRUE(fs::is_regular_file(folder / "query.json"));
    EXPECT_EQ(std::distance(fs::directory_iterator(folder), fs::directory_iterator()), 1);
    std::ifstream stream(folder / "query.json");
    const auto query = nlohmann::json::parse(stream, nullptr, false);
    ASSERT_FALSE(query.is_discarded());
    const auto expected = nlohmann::json::parse(R"({"kind": "codemodel", "version": 2})");
    ASSERT_TRUE(query.contains("requests"));
    EXPECT_NE(std::ranges::find(query["requests"], expected), query["requests"].end());
}

TEST(FileApiQuery, WritesCodemodelQueryInEmptyBuildFolder) {
    const auto build = fresh_build("empty");
    ASSERT_TRUE(agentic_cmake::cmake::write_file_api_query(build).has_value());
    expect_codemodel_query(build);
}

TEST(FileApiQuery, WritingTwiceKeepsOneValidFile) {
    const auto build = fresh_build("twice");
    ASSERT_TRUE(agentic_cmake::cmake::write_file_api_query(build).has_value());
    ASSERT_TRUE(agentic_cmake::cmake::write_file_api_query(build).has_value());
    expect_codemodel_query(build);
}

}  // namespace
