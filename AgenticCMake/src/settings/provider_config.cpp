#include "settings/provider_config.h"

#include <QCoreApplication>
#include <QString>
#include <QtEnvironmentVariables>

#include <vector>

namespace agentic_cmake::settings {

namespace {

constexpr std::string_view KeyVariable = "AGENTIC_CMAKE_API_KEY";
constexpr std::string_view UrlVariable = "AGENTIC_CMAKE_API_URL";
constexpr std::string_view ModelVariable = "AGENTIC_CMAKE_API_MODEL";

std::string missing_variables_message(const std::vector<std::string_view>& missing) {
    std::string names;
    for (const std::string_view name : missing) {
        names += names.empty() ? "" : ", ";
        names += name;
    }
    return QCoreApplication::translate("ProviderConfig", "Missing environment variables: %1")
        .arg(QString::fromStdString(names))
        .toStdString();
}

std::string without_final_slash(std::string url) {
    if (url.ends_with('/')) {
        url.pop_back();
    }
    return url;
}

}  // namespace

std::optional<std::string> read_process_environment(std::string_view name) {
    const std::string variable{name};
    if (!qEnvironmentVariableIsSet(variable.c_str())) {
        return std::nullopt;
    }
    return qEnvironmentVariable(variable.c_str()).toStdString();
}

std::expected<ProviderConfig, std::string> read_provider_config(
    const EnvironmentReader& read_variable) {
    std::vector<std::string_view> missing;
    auto read = [&](std::string_view name) {
        std::string value = read_variable(name).value_or("");
        if (value.empty()) {
            missing.push_back(name);
        }
        return value;
    };
    ProviderConfig config{.api_key = read(KeyVariable),
                          .base_url = without_final_slash(read(UrlVariable)),
                          .model = read(ModelVariable)};
    if (!missing.empty()) {
        return std::unexpected{missing_variables_message(missing)};
    }
    return config;
}

}  // namespace agentic_cmake::settings
