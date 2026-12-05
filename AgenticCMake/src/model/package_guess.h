#pragma once

#include <string>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The find_package name and the imported target guessed from a vcpkg port.
struct PackageGuess {
    std::string find_package_name;
    std::string imported_target;

    bool operator==(const PackageGuess&) const = default;
};

// The port with each `-` replaced by `_`, and `<name>::<name>`: `nlohmann-json` gives `nlohmann_json` and
// `nlohmann_json::nlohmann_json`. An empty port gives empty fields.
PackageGuess guess_package(const std::string& port);

}  // namespace agentic_cmake::model
