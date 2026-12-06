#include "loader/static_qt_auto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "cmake/condition.h"
#include "loader/static_target_settings.h"

namespace agentic_cmake::loader {
namespace {

using model::QtAuto;

constexpr std::array<std::pair<QtAuto, std::string_view>, 3> Properties{
    {{QtAuto::Moc, "AUTOMOC"}, {QtAuto::Uic, "AUTOUIC"}, {QtAuto::Rcc, "AUTORCC"}}};

constexpr std::array<std::pair<QtAuto, std::string_view>, 3> Variables{
    {{QtAuto::Moc, "CMAKE_AUTOMOC"}, {QtAuto::Uic, "CMAKE_AUTOUIC"}, {QtAuto::Rcc, "CMAKE_AUTORCC"}}};

// The switch that the property or variable `name` of `names` sets, if any.
std::optional<QtAuto> switch_named(std::span<const std::pair<QtAuto, std::string_view>> names, std::string_view name) {
    const auto found = std::ranges::find(names, name, &std::pair<QtAuto, std::string_view>::second);
    return found == names.end() ? std::nullopt : std::optional{found->first};
}

// Whether `value` is true for CMake, as a quoted if() argument: ON, TRUE, YES, Y, a non-zero number.
bool is_true(const std::string& value) {
    return cmake::evaluate_condition({{.value = value, .kind = cmake::ArgumentKind::Quoted}}, {}) ==
           cmake::Condition::True;
}

// Whether a call in `scope` is written unconditionally in the top-level CMakeLists.txt.
bool is_top_level(const Scope& scope) {
    return scope.list_file == "CMakeLists.txt" && !scope.in_block && !scope.conditional;
}

void standard_project_setup(Scope& scope, ReadState& state) {
    constexpr std::size_t MocAndUic = 2;  // CMAKE_AUTOMOC and CMAKE_AUTOUIC
    for (const auto& [which, variable] : std::span{Variables}.first(MocAndUic)) {
        const std::string name{variable};
        assign_normal(scope, name, "ON");
        state.scoped_names.insert(name);
        if (is_top_level(scope)) {
            state.qt_auto.at(which) = {.on = true, .source = model::ProjectAutoSource::StandardProjectSetup};
        }
    }
}

// Writes the AUTO* properties of `properties` (name, value pairs) on the targets named `targets`.
void write_properties(const cmake::CommandCall& call, std::span<const std::string> targets,
                      std::span<const std::string> properties, const Scope& scope, ReadState& state) {
    for (std::size_t index = 0; index + 1 < properties.size(); index += 2) {
        const auto which = switch_named(Properties, properties[index]);
        if (!which) {
            continue;
        }
        for (const auto& name : targets) {
            const auto target = std::ranges::find(state.targets, name, &model::Target::name);
            if (target == state.targets.end() || target->external) {
                continue;
            }
            const auto lock = call_lock(call.arguments, scope.in_block, scope.list_file != target->definition_file);
            target->qt_auto.at(*which) = {.on = is_true(properties[index + 1]),
                                          .origin = model::AutoOrigin::Written,
                                          .call = {.file = scope.list_file, .line = call.line, .lock = lock}};
        }
    }
}

// set_target_properties(targets... PROPERTIES name value...).
void set_target_properties(const cmake::CommandCall& call, std::span<const std::string> items, const Scope& scope,
                           ReadState& state) {
    const auto keyword = std::ranges::find(items, std::string_view{"PROPERTIES"});
    if (keyword != items.end()) {
        write_properties(call, {items.begin(), keyword}, {std::next(keyword), items.end()}, scope, state);
    }
}

// set_property(TARGET targets... PROPERTY name [value]); APPEND and APPEND_STRING change no switch.
void set_property(const cmake::CommandCall& call, std::span<const std::string> items, const Scope& scope,
                  ReadState& state) {
    const auto keyword = std::ranges::find(items, std::string_view{"PROPERTY"});
    if (items.empty() || items.front() != "TARGET" || keyword == items.end() || std::next(keyword) == items.end() ||
        std::ranges::contains(items, std::string_view{"APPEND"}) ||
        std::ranges::contains(items, std::string_view{"APPEND_STRING"})) {
        return;
    }
    const auto value = std::next(keyword, 2) == items.end() ? std::string{} : *std::next(keyword, 2);
    const std::array<std::string, 2> property{*std::next(keyword), value};
    write_properties(call, {std::next(items.begin()), keyword}, property, scope, state);
}

}  // namespace

bool is_qt_auto_command(std::string_view command) {
    return command == "set_target_properties" || command == "set_property" ||
           command == "qt_standard_project_setup" || command == "qt6_standard_project_setup";
}

void run_qt_auto_command(const cmake::CommandCall& call, Scope& scope, ReadState& state) {
    if (call.name.ends_with("standard_project_setup")) {
        standard_project_setup(scope, state);
        return;
    }
    const auto values = expand_values(call.arguments, scope, state.set_names);
    if (call.name == "set_target_properties") {
        set_target_properties(call, values.items, scope, state);
    } else {
        set_property(call, values.items, scope, state);
    }
}

model::TargetQtAuto inherited_qt_auto(const Scope& scope) {
    model::TargetQtAuto switches;
    for (const auto& [which, name] : Variables) {
        const auto value = scope.variables.find(name);
        switches.at(which).on = value != scope.variables.end() && is_true(value->second);
    }
    return switches;
}

void record_project_auto(const cmake::CommandCall& call, const Scope& scope, ReadState& state) {
    if ((call.name != "set" && call.name != "unset") || call.arguments.empty() || !is_top_level(scope)) {
        return;
    }
    const auto which = switch_named(Variables, call.arguments.front().value);
    if (!which) {
        return;
    }
    const auto value = scope.variables.find(call.arguments.front().value);
    const auto on = value != scope.variables.end() && is_true(value->second);
    using model::ProjectAutoSource;
    state.qt_auto.at(*which) = {.on = on, .source = on ? ProjectAutoSource::Set : ProjectAutoSource::None};
}

}  // namespace agentic_cmake::loader
