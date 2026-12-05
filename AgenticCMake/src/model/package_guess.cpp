#include "model/package_guess.h"

#include <algorithm>

namespace agentic_cmake::model {

PackageGuess guess_package(const std::string& port) {
    if (port.empty()) {
        return {};
    }
    auto name = port;
    std::ranges::replace(name, '-', '_');
    return {.find_package_name = name, .imported_target = name + "::" + name};
}

}  // namespace agentic_cmake::model
