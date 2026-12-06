#include "loader/static_targets.h"

#include <algorithm>
#include <array>
#include <map>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "loader/external_dependencies.h"
#include "loader/static_qt_auto.h"
#include "loader/static_target_settings.h"

namespace agentic_cmake::loader {
namespace {

// The values of `call` after the target name, expanded, those from the source folder placeholder as written.
std::vector<std::string> written_values(const cmake::CommandCall& call, const Scope& scope, const ReadState& state) {
    return call.arguments.empty()
               ? std::vector<std::string>{}
               : expand_as_written(std::span{call.arguments}.subspan(1), scope, state.set_names);
}

using model::TargetType;

// The call `call` read in `scope`, locked as call_lock says; `other_file` when it is not in the definition file.
model::DeclaringCall declaring_call(const cmake::CommandCall& call, const Scope& scope, bool other_file) {
    return {.file = scope.list_file, .line = call.line, .lock = call_lock(call.arguments, scope.in_block, other_file)};
}

// The sources that the add_* call `call` declares, none when it `declares_nothing` (custom or imported target).
model::TargetSettings add_call_settings(const cmake::CommandCall& call, bool declares_nothing, const Scope& scope,
                                        const ReadState& state) {
    if (declares_nothing) {
        return {};
    }
    auto settings = add_settings(call.name == "add_library", written_values(call, scope, state));
    set_call(settings, declaring_call(call, scope, false));
    return settings;
}

bool contains(std::span<const std::string> items, std::string_view item) {
    return std::ranges::find(items, item) != items.end();
}

bool has_target(const ReadState& state, std::string_view name) {
    return std::ranges::contains(state.targets, name, &model::Target::name);
}

// The name in the model of a target named from an unknown value written `raw`, defined in `scope` at `line`:
// a readable name, made unique with a counter (` #2`, ` #3`, ...) when another target already has it.
std::string unknown_target_name(const std::string& raw, const Scope& scope, int line, const ReadState& state) {
    const auto& path = scope.directory_path;
    auto name = path == "." ? raw : raw + " (" + path + ")";
    if (has_target(state, name)) {
        name = raw + " (" + path + ":" + std::to_string(line) + ")";
    }
    auto unique_name = name;
    for (auto counter = 2; has_target(state, unique_name); ++counter) {
        unique_name = name + " #" + std::to_string(counter);
    }
    return unique_name;
}

// The name in the model of the name `item`, of unknown value when `unknown`, written in `scope`.
std::string target_name_in(const std::string& item, bool unknown, const Scope& scope, const ReadState& state) {
    if (!unknown) {
        return item;
    }
    const auto found = state.unknown_named_targets.find(std::pair{scope.directory, item});
    return found == state.unknown_named_targets.end() ? item : found->second;
}

// Adds `target`; a later definition of a target already defined in the same directory (in another branch
// of an undecided condition) adds only its declared settings to the first definition.
void add_target(model::Target target, const Scope& scope, ReadState& state) {
    const auto existing = std::ranges::find(state.targets, target.name, &model::Target::name);
    if (existing != state.targets.end()) {
        if (existing->directory == target.directory && !existing->external && !target.external) {
            append_settings(existing->declared, target.declared);
        }
        return;
    }
    if (!target.external) {
        state.directories.at(scope.directory).targets.push_back(target.name);
    }
    state.targets.push_back(std::move(target));
}

// The type that the keyword after the name of add_library gives; none, or an unknown one, means STATIC.
TargetType library_type(const Values& args) {
    static const std::map<std::string, TargetType, std::less<>> Types{
        {"STATIC", TargetType::StaticLibrary},     {"SHARED", TargetType::SharedLibrary},
        {"MODULE", TargetType::ModuleLibrary},     {"OBJECT", TargetType::ObjectLibrary},
        {"INTERFACE", TargetType::InterfaceLibrary}, {"UNKNOWN", TargetType::Utility}};
    const auto found = args.items.size() > 1 && !args.unknown[1] ? Types.find(args.items[1]) : Types.end();
    return found == Types.end() ? TargetType::StaticLibrary : found->second;
}

// A link item that names a target or a library, not a keyword, a generator expression or a flag.
bool is_link_name(std::string_view item) {
    static constexpr std::array<std::string_view, 9> Keywords{
        "PUBLIC", "PRIVATE", "INTERFACE", "LINK_PUBLIC", "LINK_PRIVATE", "LINK_INTERFACE_LIBRARIES",
        "debug", "optimized", "general"};
    return !std::ranges::contains(Keywords, item) && !item.contains("$<") && !item.contains('>') &&
           !item.starts_with('-');
}

std::string resolve_alias(const ReadState& state, const std::string& name) {
    const auto found = state.aliases.find(name);
    return found == state.aliases.end() ? name : found->second;
}

}  // namespace

bool is_alias(const Values& values) {
    return values.items.size() > 2 && values.items[1] == "ALIAS";
}

void declare_alias(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state) {
    const auto name = target_name_in(args.items[2], args.unknown[2], scope, state);
    const auto target = std::ranges::find(state.targets, name, &model::Target::name);
    if (target != state.targets.end() && !target->external) {
        target->declared.aliases.push_back(
            {.value = args.items[0],
             .call = declaring_call(call, scope, scope.list_file != target->definition_file)});
    }
}

void run_add(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state) {
    const auto& items = args.items;
    if (is_alias(args)) {
        if (args.unknown[2]) {
            state.unknown_link_items.insert(items[2]);
        }
        declare_alias(call, args, scope, state);
        state.aliases.insert_or_assign(items[0], items[2]);
        return;
    }
    const auto is_library = call.name == "add_library";
    const auto type = call.name == "add_executable" ? TargetType::Executable
                      : is_library                  ? library_type(args)
                                                    : TargetType::Utility;
    const auto unknown_type = is_library && items.size() > 1 && args.unknown[1];
    auto name = items[0];
    if (args.unknown[0]) {
        name = unknown_target_name(items[0], scope, call.line, state);
        state.unknown_named_targets.insert_or_assign(std::pair{scope.directory, items[0]}, name);
    }
    const auto is_custom = call.name == "add_custom_target";
    const auto external = !is_custom && contains(items, "IMPORTED");
    add_target({.name = std::move(name),
                .type = type,
                .directory = scope.directory,
                .definition_file = scope.list_file,
                .definition_line = call.line,
                .external = external,
                .conditional = scope.conditional || args.unknown[0] || unknown_type,
                .editable = !is_custom && !external && !scope.in_block && !has_variable(call.arguments.front()),
                .declared = add_call_settings(call, is_custom || external, scope, state),
                .qt_auto = is_custom || external ? model::TargetQtAuto{} : inherited_qt_auto(scope)},
               scope, state);
}

void run_link(const Values& args, const Scope& scope, ReadState& state) {
    std::vector<std::string> items;
    for (std::size_t index = 1; index < args.items.size(); ++index) {
        const auto& item = args.items[index];
        items.push_back(target_name_in(item, args.unknown[index], scope, state));
        if (args.unknown[index] && items.back() == item) {
            state.unknown_link_items.insert(item);
        }
    }
    state.links.emplace_back(target_name_in(args.items.front(), args.unknown[0], scope, state), std::move(items));
}

void run_settings(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state) {
    const auto name = target_name_in(args.items.front(), args.unknown[0], scope, state);
    const auto target = std::ranges::find(state.targets, name, &model::Target::name);
    if (target != state.targets.end() && !target->external) {
        auto settings = call_settings(call.name, written_values(call, scope, state));
        set_call(settings, declaring_call(call, scope, scope.list_file != target->definition_file));
        append_settings(target->declared, settings);
    }
}

bool run_chain(const Calls& calls, const IfBranches& branches, const RecognizedChain& chain, model::ChainLines lines,
               const Scope& scope, ReadState& state) {
    const auto target = std::ranges::find(state.targets, chain.target, &model::Target::name);
    if (target == state.targets.end() || target->external || target->definition_file != scope.list_file) {
        return false;
    }
    const auto chain_index = target->chains.size();
    target->chains.push_back(chain.conditions);
    target->chain_lines.push_back(std::move(lines));
    for (std::size_t branch = 0; branch < branches.heads.size(); ++branch) {
        const auto body_end = branch + 1 < branches.heads.size() ? branches.heads[branch + 1] : branches.endif;
        for (auto index = branches.heads[branch] + 1; index < body_end; ++index) {
            const auto& call = calls[index];
            auto settings = call_settings(call.name, written_values(call, scope, state));
            set_call(settings, declaring_call(call, scope, false));
            set_branch(settings, model::ChainBranch{.chain = chain_index, .branch = branch});
            append_settings(target->declared, settings);
        }
    }
    return true;
}

model::Project build_project(ReadState state) {
    for (const auto& [name, items] : state.links) {
        const auto target = std::ranges::find(state.targets, resolve_alias(state, name), &model::Target::name);
        if (target == state.targets.end()) {
            continue;
        }
        for (const auto& item : items | std::views::filter(is_link_name)) {
            const auto dependency = resolve_alias(state, item);
            if (!contains(target->dependencies, dependency)) {
                target->dependencies.push_back(dependency);
            }
        }
    }
    auto targets = resolve_external_targets(std::move(state.targets), state.directories);
    for (auto& target : targets) {
        target.conditional = target.conditional || (target.external && state.unknown_link_items.contains(target.name));
    }
    return model::Project{std::move(state.directories), std::move(targets), std::move(state.aliases),
                          std::move(state.project_name), state.qt_auto};
}

}  // namespace agentic_cmake::loader
