#include "loader/static_commands.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>

#include "loader/static_qt_auto.h"
#include "loader/static_qt_commands.h"
#include "loader/static_target_settings.h"
#include "loader/static_targets.h"

namespace agentic_cmake::loader {
namespace {

using Arguments = std::vector<std::string>;

std::vector<std::string> split(std::string_view list) {
    if (list.empty()) {
        return {};
    }
    return std::views::split(list, ';') | std::ranges::to<std::vector<std::string>>();
}

bool contains(std::span<const std::string> items, std::string_view item) {
    return std::ranges::find(items, item) != items.end();
}

// Adds the entry of a cache variable, or with `force` replaces the value of its entry.
void add_entry(ReadState& state, cmake::CacheEntry entry, bool force) {
    const auto found = std::ranges::find(state.entries, entry.name, &cmake::CacheEntry::name);
    if (found == state.entries.end()) {
        state.entries.push_back(std::move(entry));
    } else if (force) {
        found->value = std::move(entry.value);
    }
}

// Gives `name` the cache value `value` (nullopt when unknown): with `force` it replaces the cache entry,
// otherwise only creates an entry that the cache does not hold. A normal value of the same name hides
// it, and an unknown name stays unknown.
void assign_cache(Scope& scope, const std::string& name, std::optional<std::string> value, bool force) {
    if (!force && scope.cache.contains(name)) {
        return;
    }
    scope.cache.insert_or_assign(name, value);
    if (scope.unknown_names.contains(name) || scope.normal_names.contains(name)) {
        return;
    }
    scope.undefined_names.erase(name);
    if (value) {
        scope.variables.insert_or_assign(name, std::move(*value));
    } else {
        make_unknown(scope, name);
    }
}

// set(NAME values...), set(NAME values... CACHE TYPE help [FORCE]), set(NAME values... PARENT_SCOPE).
void run_set(const Values& args, Scope& scope, ReadState& state) {
    const auto& name = args.items.front();
    const auto values = std::span{args.items}.subspan(1);
    if (values.empty()) {
        unset_normal(scope, name);
        return;
    }
    const auto cache = std::ranges::find(values, std::string_view{"CACHE"});
    const auto parent_scope = cache == values.end() && values.back() == "PARENT_SCOPE";
    const auto value_end = parent_scope ? values.size() - 1 : static_cast<std::size_t>(cache - values.begin());
    const auto value = args.known_join(1, value_end + 1);
    if (parent_scope) {
        state.shared_names.insert(name);
        if (value_end == 0) {
            unset_parent(scope, name);
        } else {
            assign_parent(scope, name, value);
        }
        return;
    }
    if (cache == values.end()) {
        state.scoped_names.insert(name);
        assign_normal_or_unknown(scope, name, value);
        return;
    }
    const auto after_cache = std::span{std::next(cache), values.end()};
    const auto type = after_cache.empty() ? std::string{} : after_cache[0];
    const auto force = type == "INTERNAL" || contains(after_cache, "FORCE");  // INTERNAL implies FORCE
    if (type != "INTERNAL") {  // hidden, as the cmake-backed mode hides them
        add_entry(state, {.name = name, .type = type, .value = args.written_join(1, value_end + 1),
                          .help = after_cache.size() < 2 ? "" : after_cache[1]}, force);
    }
    state.shared_names.insert(name);
    assign_cache(scope, name, value, force);
}

// unset(NAME), unset(NAME CACHE), unset(NAME PARENT_SCOPE): the last unsets the variable in the parent
// directory, and CACHE removes the cache value only, so that a name without a normal value becomes undefined.
void run_unset(const Arguments& args, Scope& scope, ReadState& state) {
    const auto& name = args.front();
    const auto keyword = args.size() > 1 ? std::string_view{args[1]} : std::string_view{};
    if (keyword == "PARENT_SCOPE") {
        state.shared_names.insert(name);
        unset_parent(scope, name);
        return;
    }
    if (keyword == "CACHE") {
        scope.cache.erase(name);
        if (!scope.normal_names.contains(name) && !scope.unknown_names.contains(name)) {
            scope.variables.erase(name);
            scope.undefined_names.insert(name);
        }
        return;
    }
    unset_normal(scope, name);
}

// option(NAME help [value]): a BOOL entry, OFF unless given; a normal value of the name makes it do
// nothing, so a name that may have one only maybe creates the cache entry.
void run_option(const Values& args, Scope& scope, ReadState& state) {
    const auto& name = args.items[0];
    const auto given = args.items.size() > 2;
    add_entry(state, {.name = name, .type = "BOOL", .value = given ? args.items[2] : "OFF",
                      .help = args.items.size() > 1 ? args.items[1] : ""},
              false);
    state.shared_names.insert(name);
    if (scope.unknown_names.contains(name)) {
        scope.cache.try_emplace(name, std::nullopt);
    } else if (!scope.normal_names.contains(name)) {
        assign_cache(scope, name, given ? args.known_join(2, 3) : "OFF", false);
    }
}

// list(APPEND|PREPEND|REMOVE_ITEM LIST items...); the other list operations change nothing.
void run_list(const Values& values, Scope& scope, ReadState& state) {
    const auto& args = values.items;
    if (args.size() < 2 || scope.unknown_names.contains(args[1])) {
        return;  // a list of unknown value stays unknown
    }
    const auto& operation = args[0];
    if (operation != "APPEND" && operation != "PREPEND" && operation != "REMOVE_ITEM") {
        return;
    }
    state.scoped_names.insert(args[1]);
    if (!values.known_join(2, args.size())) {
        assign_normal_or_unknown(scope, args[1], std::nullopt);
        return;
    }
    const auto current = scope.variables.find(args[1]);
    auto items = current == scope.variables.end() ? std::vector<std::string>{} : split(current->second);
    const auto operands = std::span{args}.subspan(2);
    if (operation == "APPEND") {
        items.insert(items.end(), operands.begin(), operands.end());
    } else if (operation == "PREPEND") {
        items.insert(items.begin(), operands.begin(), operands.end());
    } else {
        std::erase_if(items, [&](const std::string& item) { return contains(operands, item); });
    }
    assign_normal(scope, args[1], join_list(items));
}

void run_project(const Arguments& args, Scope& scope, ReadState& state) {
    const auto& name = args.front();
    const auto current = scope.variables.find("CMAKE_CURRENT_SOURCE_DIR");
    const auto source_dir = current == scope.variables.end() ? std::string{} : current->second;
    assign_normal(scope, "PROJECT_NAME", name);
    assign_normal(scope, "PROJECT_SOURCE_DIR", source_dir);
    assign_normal(scope, name + "_SOURCE_DIR", source_dir);
    scope.variables.try_emplace("CMAKE_PROJECT_NAME", name);
    if (scope.list_file == "CMakeLists.txt" && state.project_name.empty()) {
        state.project_name = name;
    }
    state.scoped_names.insert({"PROJECT_NAME", "PROJECT_SOURCE_DIR", name + "_SOURCE_DIR", "CMAKE_PROJECT_NAME"});
}

// Runs the commands of run_command but those of the AUTO* switches.
void run_other_command(const cmake::CommandCall& call, Scope& scope, ReadState& state) {
    using ValueRunner = std::function<void(const Values&)>;
    const std::map<std::string_view, ValueRunner> value_runners{
        {"set", [&](const Values& args) { run_set(args, scope, state); }},
        {"option", [&](const Values& args) { run_option(args, scope, state); }},
        {"list", [&](const Values& args) { run_list(args, scope, state); }},
        {"add_executable", [&](const Values& args) { run_add(call, args, scope, state); }},
        {"add_library", [&](const Values& args) { run_add(call, args, scope, state); }},
        {"add_custom_target", [&](const Values& args) { run_add(call, args, scope, state); }},
        {"target_link_libraries", [&](const Values& args) { run_link(args, scope, state); }},
    };
    const auto value_runner = value_runners.find(call.name);
    const auto declares_settings = is_settings_command(call.name);
    if (value_runner != value_runners.end() || declares_settings) {
        const auto values = expand_values(call.arguments, scope, state.set_names);
        if (values.items.empty()) {
            return;
        }
        if (value_runner != value_runners.end()) {
            value_runner->second(values);
        }
        if (declares_settings) {
            run_settings(call, values, scope, state);
        }
        return;
    }
    using Runner = std::function<void(const Arguments&)>;
    const std::map<std::string_view, Runner> runners{
        {"unset", [&](const Arguments& args) { run_unset(args, scope, state); }},
        {"project", [&](const Arguments& args) { run_project(args, scope, state); }},
    };
    const auto runner = runners.find(call.name);
    const auto args = cmake::expand_arguments(call.arguments, scope.variables);
    if (runner != runners.end() && !args.empty()) {
        runner->second(args);
    }
}

}  // namespace

void run_command(const cmake::CommandCall& call, Scope& scope, ReadState& state) {
    if (is_qt_auto_command(call.name)) {
        run_qt_auto_command(call, scope, state);
        return;
    }
    if (is_qt_command(call.name)) {
        run_qt_command(call, scope, state);
        return;
    }
    run_other_command(call, scope, state);
    record_project_auto(call, scope, state);
}

}  // namespace agentic_cmake::loader
