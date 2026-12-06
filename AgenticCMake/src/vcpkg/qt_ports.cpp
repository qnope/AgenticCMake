#include "vcpkg/qt_ports.h"

#include <algorithm>
#include <array>
#include <ranges>

namespace vcpkg {

namespace {

struct QtModule {
    std::string_view name;
    std::string_view port;
    std::string_view feature;
};

// The names are those of the ports and features of vcpkg's registry.
constexpr std::array QtModules{
    QtModule{"Core", "qtbase", ""},
    QtModule{"Gui", "qtbase", "gui"},
    QtModule{"Widgets", "qtbase", "widgets"},
    QtModule{"Network", "qtbase", "network"},
    QtModule{"Sql", "qtbase", "sql"},
    QtModule{"Concurrent", "qtbase", "concurrent"},
    QtModule{"Test", "qtbase", "testlib"},
    QtModule{"Svg", "qtsvg", ""},
    QtModule{"Qml", "qtdeclarative", ""},
    QtModule{"Quick", "qtdeclarative", ""},
    QtModule{"Charts", "qtcharts", ""},
    QtModule{"Multimedia", "qtmultimedia", ""},
};

} // namespace

std::vector<std::string> qt_modules() {
    return QtModules | std::views::transform([](const QtModule& module) { return std::string{module.name}; })
         | std::ranges::to<std::vector>();
}

std::optional<QtPort> qt_port(std::string_view module) {
    const auto found = std::ranges::find(QtModules, module, &QtModule::name);
    if (found == QtModules.end()) {
        return std::nullopt;
    }
    return QtPort{std::string{found->port}, std::string{found->feature}};
}

} // namespace vcpkg
