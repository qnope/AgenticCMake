#include "loader/static_qt_commands.h"

#include <algorithm>
#include <array>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <vector>

#include "loader/static_target_settings.h"
#include "loader/static_targets.h"

namespace agentic_cmake::loader {
namespace {

constexpr std::array<std::string_view, 3> Prefixes{"qt_", "qt6_", "qt5_"};

// The name of `command` without its qt_, qt6_ or qt5_ prefix; empty without one.
std::string_view qt_command_name(std::string_view command) {
    for (const auto prefix : Prefixes) {
        if (command.starts_with(prefix)) {
            return command.substr(prefix.size());
        }
    }
    return {};
}

// add_executable or add_library run with the arguments of `call`, without MANUAL_FINALIZATION; the name
// and type of the target stay as written, since the app rewrites only add_* calls.
void run_qt_add(const cmake::CommandCall& call, std::string_view plain_name, const Scope& scope, ReadState& state) {
    auto plain_call = call;
    plain_call.name = plain_name;
    std::erase(plain_call.arguments, cmake::Argument{.value = "MANUAL_FINALIZATION"});
    const auto values = expand_values(plain_call.arguments, scope, state.set_names);
    if (values.items.empty()) {
        return;
    }
    run_add(plain_call, values, scope, state);
    for (auto& target : state.targets) {
        if (target.definition_file == scope.list_file && target.definition_line == call.line) {
            target.editable = false;
        }
    }
}

// The values after the FILES keyword of qt_add_resources, up to its next keyword.
std::vector<std::string> resource_files(std::span<const std::string> values) {
    static constexpr std::array<std::string_view, 7> Keywords{"PREFIX", "LANG", "BASE", "OUTPUT_TARGETS",
                                                              "BIG_RESOURCES", "OPTIONS", "FILES"};
    const auto files = std::ranges::find(values, std::string_view{"FILES"});
    if (files == values.end()) {
        return {};
    }
    const auto first = std::next(files);
    const auto last = std::ranges::find_if(first, values.end(), [](const std::string& value) {
        return std::ranges::contains(Keywords, value);
    });
    return {first, last};
}

// qt_add_resources(<target> <name> ... FILES files...): the files become resources of the target.
void run_target_resources(const cmake::CommandCall& call, const Values& args, const Scope& scope,
                          ReadState& state) {
    const auto target = std::ranges::find(state.targets, args.items.front(), &model::Target::name);
    if (args.unknown[0] || target == state.targets.end() || target->external) {
        return;
    }
    const auto written = expand_as_written(std::span{call.arguments}.subspan(1), scope, state.set_names);
    const model::DeclaringCall declaring{
        .file = scope.list_file,
        .line = call.line,
        .lock = call_lock(call.arguments, scope.in_block, scope.list_file != target->definition_file)};
    for (auto& file : resource_files(written)) {
        target->declared.resources.push_back({.value = std::move(file), .call = declaring});
    }
}

// qt_add_resources(<VAR> files...) or qt_wrap_ui(<VAR> files...), with optional OPTIONS at the end: the
// files are appended to the variable.
void run_variable_files(const Values& args, Scope& scope, ReadState& state) {
    const auto& name = args.items.front();
    if (scope.unknown_names.contains(name)) {
        return;  // a list of unknown value stays unknown
    }
    state.scoped_names.insert(name);
    const auto options = std::ranges::find(args.items, std::string_view{"OPTIONS"});
    const auto end = static_cast<std::size_t>(options - args.items.begin());
    const auto added = args.known_join(1, end);
    if (!added) {
        assign_normal_or_unknown(scope, name, std::nullopt);
        return;
    }
    const auto current = scope.variables.find(name);
    std::vector<std::string> items;
    if (current != scope.variables.end() && !current->second.empty()) {
        items.push_back(current->second);
    }
    if (!added->empty()) {
        items.push_back(*added);
    }
    assign_normal(scope, name, join_list(items));
}

}  // namespace

bool is_qt_command(std::string_view command) {
    const auto name = qt_command_name(command);
    const auto qt5 = command.starts_with("qt5_");
    return name == "add_resources" || name == "wrap_ui" ||
           (!qt5 && (name == "add_executable" || name == "add_library"));
}

void run_qt_command(const cmake::CommandCall& call, Scope& scope, ReadState& state) {
    const auto name = qt_command_name(call.name);
    if (name == "add_executable" || name == "add_library") {
        run_qt_add(call, name, scope, state);
        return;
    }
    const auto values = expand_values(call.arguments, scope, state.set_names);
    if (values.items.empty()) {
        return;
    }
    const auto target_form = std::ranges::contains(values.items, std::string_view{"FILES"}) ||
                             std::ranges::contains(state.targets, values.items.front(), &model::Target::name);
    if (name == "add_resources" && target_form) {
        run_target_resources(call, values, scope, state);
    } else {
        run_variable_files(values, scope, state);
    }
}

}  // namespace agentic_cmake::loader
