#pragma once

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

// The configuration of the language model provider, read from the environment.
namespace agentic_cmake::settings {

struct ProviderConfig {
    std::string api_key;
    std::string base_url;  // without a final '/'
    std::string model;

    bool operator==(const ProviderConfig&) const = default;
};

// The value of an environment variable, or nothing when it is unset.
using EnvironmentReader = std::function<std::optional<std::string>(std::string_view name)>;

// The value of a variable of the environment of the process.
std::optional<std::string> read_process_environment(std::string_view name);

// The configuration from AGENTIC_CMAKE_API_KEY, AGENTIC_CMAKE_API_URL and
// AGENTIC_CMAKE_API_MODEL, or a refusal that names each one unset or empty.
std::expected<ProviderConfig, std::string> read_provider_config(
    const EnvironmentReader& read_variable = read_process_environment);

}  // namespace agentic_cmake::settings
