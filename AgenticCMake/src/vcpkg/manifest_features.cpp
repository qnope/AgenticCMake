#include "vcpkg/manifest_features.h"

#include "vcpkg/manifest_json.h"

#include <algorithm>
#include <expected>
#include <iterator>
#include <utility>

namespace vcpkg {

namespace {

using manifest_json::Json;

// The entry of "dependencies" that names `port`, appended as its name alone
// when missing.
Json& port_entry(Json& manifest, std::string_view port) {
    Json& dependencies = manifest["dependencies"];
    if (dependencies.is_null()) {
        dependencies = Json::array();
    }
    const auto found = std::ranges::find_if(
        dependencies, [port](const Json& entry) { return manifest_json::has_name(entry, port); });
    if (found != dependencies.end()) {
        return *found;
    }
    dependencies.push_back(std::string{port});
    return dependencies.back();
}

// Whether the "features" of the object `entry`, when present, is an array.
bool has_valid_features(const Json& entry) {
    const auto features = entry.is_object() ? entry.find("features") : entry.end();
    return features == entry.end() || features->is_array();
}

ManifestResult invalid_features(std::string_view port) {
    return std::unexpected{R"(in vcpkg.json, the "features" of )" + std::string{port} + " is not an array"};
}

void add_features(Json& entry, const std::vector<std::string>& features) {
    for (const std::string& feature : features) {
        if (entry.is_string()) {
            entry = Json{{"name", entry}, {"features", Json::array()}};
        }
        Json& listed = entry["features"];
        if (std::ranges::none_of(listed, [&feature](const Json& f) { return manifest_json::has_name(f, feature); })) {
            listed.push_back(feature);
        }
    }
}

void remove_features(Json& entry, const std::vector<std::string>& features) {
    const auto listed = entry.find("features");
    if (listed == entry.end()) {
        return;
    }
    Json kept = Json::array();
    const auto is_removed = [&features](const Json& listed_feature) {
        return std::ranges::any_of(
            features, [&listed_feature](const auto& feature) { return manifest_json::has_name(listed_feature, feature); });
    };
    std::ranges::remove_copy_if(*listed, std::back_inserter(kept), is_removed);
    if (!kept.empty()) {
        *listed = std::move(kept);
        return;
    }
    entry.erase(listed);
    if (entry.size() == 1) {
        entry = entry["name"];
    }
}

} // namespace

ManifestResult add_port_features(std::string_view manifest, std::string_view port,
                                 const std::vector<std::string>& features) {
    return manifest_json::parse(manifest).and_then([port, &features](Json json) -> ManifestResult {
        Json& entry = port_entry(json, port);
        if (!has_valid_features(entry)) {
            return invalid_features(port);
        }
        add_features(entry, features);
        return manifest_json::to_text(json);
    });
}

ManifestResult remove_port_features(std::string_view manifest, std::string_view port,
                                    const std::vector<std::string>& features) {
    return manifest_json::parse(manifest).and_then([port, &features](Json json) -> ManifestResult {
        const auto dependencies = json.find("dependencies");
        if (dependencies == json.end()) {
            return manifest_json::to_text(json);
        }
        for (Json& entry : *dependencies) {
            if (!entry.is_object() || !manifest_json::has_name(entry, port)) {
                continue;
            }
            if (!has_valid_features(entry)) {
                return invalid_features(port);
            }
            remove_features(entry, features);
        }
        return manifest_json::to_text(json);
    });
}

} // namespace vcpkg
