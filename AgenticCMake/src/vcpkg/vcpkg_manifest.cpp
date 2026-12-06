#include "vcpkg/vcpkg_manifest.h"

#include "vcpkg/manifest_json.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace vcpkg {

using manifest_json::Json;

ManifestResult add_port(std::string_view manifest, std::string_view port) {
    return manifest_json::parse(manifest).transform([port](Json json) {
        Json& dependencies = json["dependencies"];
        if (dependencies.is_null()) {
            dependencies = Json::array();
        }
        if (std::ranges::none_of(dependencies,
                                 [port](const Json& entry) { return manifest_json::has_name(entry, port); })) {
            dependencies.push_back(std::string{port});
        }
        return manifest_json::to_text(json);
    });
}

ManifestResult remove_port(std::string_view manifest, std::string_view port) {
    return manifest_json::parse(manifest).transform([port](Json json) {
        const auto dependencies = json.find("dependencies");
        if (dependencies != json.end()) {
            Json kept = Json::array();
            std::ranges::copy_if(*dependencies, std::back_inserter(kept),
                                 [port](const Json& entry) { return !manifest_json::has_name(entry, port); });
            *dependencies = std::move(kept);
        }
        return manifest_json::to_text(json);
    });
}

} // namespace vcpkg
