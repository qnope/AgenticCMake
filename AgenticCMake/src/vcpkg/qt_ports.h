#pragma once

#include "vcpkg/fwd_decls.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vcpkg {

// The vcpkg port that provides a Qt module, and the feature of that port that
// builds it; an empty feature means the port alone provides the module.
struct QtPort {
    std::string port;
    std::string feature;

    friend bool operator==(const QtPort&, const QtPort&) = default;
};

// The names of the Qt modules the app offers (as in `Qt6::<name>`), in the
// order they are shown.
[[nodiscard]] std::vector<std::string> qt_modules();

// The port and feature of the Qt module `module` (case-sensitive), or nothing
// when the module is not one of qt_modules().
[[nodiscard]] std::optional<QtPort> qt_port(std::string_view module);

} // namespace vcpkg
