#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "settings/provider_config.h"

using namespace agentic_cmake;

namespace {

using Environment = std::map<std::string, std::string, std::less<>>;

// Reads the configuration from a fake environment, never from the real one.
std::expected<settings::ProviderConfig, std::string> read_config(const Environment& environment) {
    return settings::read_provider_config(
        [&environment](std::string_view name) -> std::optional<std::string> {
            const auto found = environment.find(name);
            if (found == environment.end()) {
                return std::nullopt;
            }
            return found->second;
        });
}

Environment full_environment() {
    return {{"AGENTIC_CMAKE_API_KEY", "k"},
            {"AGENTIC_CMAKE_API_URL", "https://api.anthropic.com/v1"},
            {"AGENTIC_CMAKE_API_MODEL", "m"}};
}

}  // namespace

TEST(ProviderConfig, HoldsTheKeyTheUrlAndTheModelOfTheEnvironment) {
    const auto config = read_config(full_environment());
    ASSERT_TRUE(config.has_value()) << config.error();
    EXPECT_EQ(config->api_key, "k");
    EXPECT_EQ(config->base_url, "https://api.anthropic.com/v1");
    EXPECT_EQ(config->model, "m");
}

TEST(ProviderConfig, RefusesAnUnsetKeyAndNamesOnlyTheKey) {
    auto environment = full_environment();
    environment.erase("AGENTIC_CMAKE_API_KEY");
    const auto config = read_config(environment);
    ASSERT_FALSE(config.has_value());
    EXPECT_NE(config.error().find("AGENTIC_CMAKE_API_KEY"), std::string::npos);
    EXPECT_EQ(config.error().find("AGENTIC_CMAKE_API_URL"), std::string::npos);
    EXPECT_EQ(config.error().find("AGENTIC_CMAKE_API_MODEL"), std::string::npos);
}

TEST(ProviderConfig, RefusesAnEmptyUrlAndAnEmptyModelAndNamesBothNotTheKey) {
    auto environment = full_environment();
    environment["AGENTIC_CMAKE_API_URL"] = "";
    environment["AGENTIC_CMAKE_API_MODEL"] = "";
    const auto config = read_config(environment);
    ASSERT_FALSE(config.has_value());
    EXPECT_NE(config.error().find("AGENTIC_CMAKE_API_URL"), std::string::npos);
    EXPECT_NE(config.error().find("AGENTIC_CMAKE_API_MODEL"), std::string::npos);
    EXPECT_EQ(config.error().find("AGENTIC_CMAKE_API_KEY"), std::string::npos);
}

TEST(ProviderConfig, RefusesAnUnsetKeyAndModelAndNamesBothNotTheUrl) {
    auto environment = full_environment();
    environment.erase("AGENTIC_CMAKE_API_KEY");
    environment.erase("AGENTIC_CMAKE_API_MODEL");
    const auto config = read_config(environment);
    ASSERT_FALSE(config.has_value());
    EXPECT_NE(config.error().find("AGENTIC_CMAKE_API_KEY"), std::string::npos);
    EXPECT_NE(config.error().find("AGENTIC_CMAKE_API_MODEL"), std::string::npos);
    EXPECT_EQ(config.error().find("AGENTIC_CMAKE_API_URL"), std::string::npos);
}

TEST(ProviderConfig, DropsTheFinalSlashOfTheUrl) {
    auto environment = full_environment();
    environment["AGENTIC_CMAKE_API_URL"] = "https://api.anthropic.com/v1/";
    const auto config = read_config(environment);
    ASSERT_TRUE(config.has_value()) << config.error();
    EXPECT_EQ(*config, *read_config(full_environment()));
    EXPECT_EQ(config->base_url, "https://api.anthropic.com/v1");
}
