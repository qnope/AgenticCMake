#include "vcpkg/vcpkg_manifest.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <expected>
#include <iterator>
#include <utility>

namespace vcpkg {

namespace {

using Json = nlohmann::ordered_json;

constexpr int Indent = 2;

bool is_blank(std::string_view text) {
    return std::ranges::all_of(text, [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
}

// An empty text is an empty manifest. Parses without exceptions, so that a
// malformed manifest is reported instead of thrown.
std::expected<Json, std::string> parse(std::string_view manifest) {
    Json json = is_blank(manifest) ? Json::object() : Json::parse(manifest, nullptr, false);
    if (json.is_discarded()) {
        return std::unexpected{std::string{"vcpkg.json is not valid JSON"}};
    }
    if (!json.is_object()) {
        return std::unexpected{std::string{"vcpkg.json is valid JSON, but its root is not an object"}};
    }
    const auto dependencies = json.find("dependencies");
    if (dependencies != json.end() && !dependencies->is_array()) {
        return std::unexpected{std::string{R"(in vcpkg.json, "dependencies" is not an array)"}};
    }
    return json;
}

std::string to_text(const Json& json) {
    return json.dump(Indent) + '\n';
}

bool names_port(const Json& entry, std::string_view port) {
    if (entry.is_string()) {
        return entry.get_ref<const std::string&>() == port;
    }
    const auto name = entry.is_object() ? entry.find("name") : entry.end();
    return name != entry.end() && name->is_string() && name->get_ref<const std::string&>() == port;
}

} // namespace

ManifestResult add_port(std::string_view manifest, std::string_view port) {
    return parse(manifest).transform([port](Json json) {
        Json& dependencies = json["dependencies"];
        if (dependencies.is_null()) {
            dependencies = Json::array();
        }
        if (std::ranges::none_of(dependencies, [port](const Json& entry) { return names_port(entry, port); })) {
            dependencies.push_back(std::string{port});
        }
        return to_text(json);
    });
}

ManifestResult remove_port(std::string_view manifest, std::string_view port) {
    return parse(manifest).transform([port](Json json) {
        const auto dependencies = json.find("dependencies");
        if (dependencies != json.end()) {
            Json kept = Json::array();
            std::ranges::copy_if(*dependencies, std::back_inserter(kept),
                                 [port](const Json& entry) { return !names_port(entry, port); });
            *dependencies = std::move(kept);
        }
        return to_text(json);
    });
}

} // namespace vcpkg
