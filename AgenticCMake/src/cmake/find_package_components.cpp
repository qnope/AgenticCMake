#include "cmake/find_package_components.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string_view>

#include "cmake/call_lines.h"
#include "cmake/find_package_edit.h"

namespace agentic_cmake::cmake {

namespace {

// The keywords of find_package that end a list of components.
bool is_keyword(std::string_view argument) {
    static const std::set<std::string, std::less<>> Keywords{
        "EXACT",   "QUIET",  "REQUIRED", "COMPONENTS", "OPTIONAL_COMPONENTS", "CONFIG",        "MODULE",
        "GLOBAL",  "NAMES",  "CONFIGS",  "HINTS",      "PATHS",               "PATH_SUFFIXES", "REGISTRY_VIEW",
        "BYPASS_PROVIDER", "CMAKE_FIND_ROOT_PATH_BOTH", "ONLY_CMAKE_FIND_ROOT_PATH"};
    return Keywords.contains(argument) || argument.starts_with("NO_");
}

// The first unconditional `find_package(<package> ...)` call of the calls.
std::optional<LocatedCall> package_call(const std::vector<LocatedCall>& calls, std::string_view package) {
    const auto found = std::ranges::find_if(calls, [&](const LocatedCall& located) {
        return located.unconditional && located.call.name == "find_package" && !located.call.arguments.empty() &&
               located.call.arguments.front().value == package;
    });
    return found == calls.end() ? std::nullopt : std::optional{*found};
}

// The arguments of a find_package call, its components apart: those before them (with the `COMPONENTS` keyword,
// added when the call has none), the components, and those after them.
struct ComponentsCall {
    std::vector<Argument> before;
    std::vector<Argument> components;
    std::vector<Argument> after;

    explicit ComponentsCall(const std::vector<Argument>& arguments) {
        const auto keyword = std::ranges::find(arguments, std::string_view{"COMPONENTS"}, &Argument::value);
        if (keyword == arguments.end()) {
            before = arguments;
            before.push_back(unquoted("COMPONENTS"));
            return;
        }
        const auto end = std::find_if(std::next(keyword), arguments.end(),
                                      [](const Argument& argument) { return is_keyword(argument.value); });
        before.assign(arguments.begin(), std::next(keyword));
        components.assign(std::next(keyword), end);
        after.assign(end, arguments.end());
    }

    [[nodiscard]] std::string text() const {
        auto arguments = before;
        arguments.insert(arguments.end(), components.begin(), components.end());
        arguments.insert(arguments.end(), after.begin(), after.end());
        return "find_package(" + joined(arguments) + ")";
    }
};

// `text` with the call written again with `components` appended to its components; `text` when none is missing.
std::string add_to_call(std::string_view text, const LocatedCall& located, const std::vector<std::string>& components) {
    ComponentsCall call{located.call.arguments};
    const auto count = call.components.size();
    for (const auto& component : components) {
        if (!std::ranges::contains(call.components, component, &Argument::value)) {
            call.components.push_back(unquoted(component));
        }
    }
    if (call.components.size() == count) {
        return std::string{text};
    }
    Lines lines{text};
    lines.replace(located.call.line, located.last_line, call.text());
    return lines.text();
}

}  // namespace

std::string add_find_package_components(std::string_view text, std::string_view package,
                                        const std::vector<std::string>& components) {
    if (const auto located = package_call(located_calls(text), package)) {
        return add_to_call(text, *located, components);
    }
    const auto added = add_find_package(text, package);
    auto located = *package_call(located_calls(added), package);
    located.call.arguments = {unquoted(package), unquoted("REQUIRED")};
    return add_to_call(added, located, components);
}

std::string remove_find_package_components(std::string_view text, std::string_view package,
                                           const std::vector<std::string>& components) {
    const auto located = package_call(located_calls(text), package);
    if (!located) {
        return std::string{text};
    }
    ComponentsCall call{located->call.arguments};
    const auto removed = std::ranges::remove_if(call.components, [&](const Argument& argument) {
        return std::ranges::contains(components, argument.value);
    });
    if (removed.empty()) {
        return std::string{text};
    }
    call.components.erase(removed.begin(), removed.end());
    Lines lines{text};
    lines.replace(located->call.line, located->last_line,
                  call.components.empty() ? std::nullopt : std::optional{call.text()});
    return lines.text();
}

}  // namespace agentic_cmake::cmake
