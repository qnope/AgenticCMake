#include "vcpkg/manifest_json.h"

#include <algorithm>
#include <cctype>

namespace vcpkg::manifest_json {

namespace {

constexpr int Indent = 2;

bool is_blank(std::string_view text) {
    return std::ranges::all_of(text, [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
}

} // namespace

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

bool has_name(const Json& entry, std::string_view name) {
    if (entry.is_string()) {
        return entry.get_ref<const std::string&>() == name;
    }
    const auto found = entry.is_object() ? entry.find("name") : entry.end();
    return found != entry.end() && found->is_string() && found->get_ref<const std::string&>() == name;
}

} // namespace vcpkg::manifest_json
