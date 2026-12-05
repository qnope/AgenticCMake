#include "loader/target_entries.h"

#include <algorithm>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace agentic_cmake::loader {

namespace {

using nlohmann::json;

// Utility targets that Visual Studio and Xcode add on their own; they are not the project's.
bool is_generator_target(const json& entry) {
    static const std::vector<std::string> Names{"ALL_BUILD", "ZERO_CHECK", "INSTALL", "install",
                                                "RUN_TESTS", "PACKAGE", "package"};
    return std::ranges::find(Names, entry.value("name", "")) != Names.end();
}

}  // namespace

// Interface libraries are listed apart, as abstract targets.
std::vector<json> target_entries(const json& configuration) {
    std::vector<json> entries;
    for (const auto* key : {"targets", "abstractTargets"}) {
        for (const auto& entry : configuration.value(key, json::array())) {
            if (!is_generator_target(entry)) {
                entries.push_back(entry);
            }
        }
    }
    return entries;
}

bool is_generator_provided(const json& reply_target) {
    return reply_target.contains("isGeneratorProvided") && reply_target.at("isGeneratorProvided") == true;
}

}  // namespace agentic_cmake::loader
