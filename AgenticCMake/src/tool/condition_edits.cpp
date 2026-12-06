#include "tool/condition_edits.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <expected>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "model/project.h"
#include "model/target_settings.h"

namespace agentic_cmake::tool {

namespace {

using model::ChainBranch;

// Every message is translated in the context "ConditionEdits"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "ConditionEdits";

using Checked = std::expected<void, std::string>;

std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate(Context, text).toStdString()};
}

std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    return std::unexpected{QCoreApplication::translate(Context, text)
                               .arg(QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size())))
                               .toStdString()};
}

// The values of every category of `settings`, in the order of SettingCategory.
std::array<std::vector<SettingValue>*, 6> all_values(TargetSettings& settings) {
    return {&settings.sources,       &settings.include_directories, &settings.compile_definitions,
            &settings.compile_options, &settings.compile_features,  &settings.links};
}

std::vector<SettingValue>& values_of(TargetSettings& settings, SettingCategory category) {
    return *all_values(settings).at(static_cast<std::size_t>(category));
}

Checked check_condition(const cmake::BlockCondition& condition, const Project& project) {
    if (!condition.option && !condition.compiler && !condition.platform) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The condition has no term"));
    }
    if (condition.option && !project.find_option(condition.option->name)) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The option %1 is not declared"), condition.option->name);
    }
    if (condition.compiler && condition.compiler->compilers.empty()) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The compiler term lists no compiler"));
    }
    if (condition.platform && condition.platform->platforms.empty()) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The platform term lists no platform"));
    }
    return {};
}

Checked check_configuration(const std::optional<cmake::ConfigurationTerm>& configuration) {
    if (configuration && configuration->configurations.empty()) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The configuration term lists no configuration"));
    }
    return {};
}

// Inserts a branch at `position` of the chain `chain` of `target`; the values of the later branches follow it.
void insert_branch(Target& target, std::size_t chain, std::size_t position,
                   std::optional<cmake::BlockCondition> condition) {
    auto& branches = target.chains[chain];
    branches.insert(branches.begin() + static_cast<std::ptrdiff_t>(position), std::move(condition));
    if (chain < target.chain_lines.size()) {
        auto& bodies = target.chain_lines[chain].bodies;
        if (position <= bodies.size()) {
            bodies.insert(bodies.begin() + static_cast<std::ptrdiff_t>(position), model::BodyLines{});
        }
    }
    for (auto* values : all_values(target.declared)) {
        for (auto& value : *values) {
            if (value.branch && value.branch->chain == chain && value.branch->branch >= position) {
                ++value.branch->branch;
            }
        }
    }
}

// The branch of a new block: the chain of a single branch with this condition, else a new chain at the end.
ChainBranch new_block(Target& target, const cmake::BlockCondition& condition) {
    const auto found = std::ranges::find(target.chains, cmake::ChainConditions{condition});
    if (found != target.chains.end()) {
        return {.chain = static_cast<std::size_t>(found - target.chains.begin()), .branch = 0};
    }
    target.chains.push_back({condition});
    return {.chain = target.chains.size() - 1, .branch = 0};
}

// The branch of the chain with this condition (none: the `else`), added when the chain has none: a new
// `elseif` before the `else`, a new `else` at the end.
ChainBranch chain_branch(Target& target, std::size_t chain, const std::optional<cmake::BlockCondition>& condition) {
    const auto& branches = target.chains[chain];
    const auto found = std::ranges::find(branches, condition);
    if (found != branches.end()) {
        return {.chain = chain, .branch = static_cast<std::size_t>(found - branches.begin())};
    }
    const bool has_else = !branches.empty() && !branches.back().has_value();
    const auto position = condition && has_else ? branches.size() - 1 : branches.size();
    insert_branch(target, chain, position, condition);
    return {.chain = chain, .branch = position};
}

// The branch where `block` puts a value of `target`, after adding it to the chains of the target if needed.
std::expected<std::optional<ChainBranch>, std::string> place(Target& target, const BlockRequest& block,
                                                             const Project& project) {
    if (const auto* request = std::get_if<NewBlock>(&block)) {
        if (auto checked = check_condition(request->condition, project); !checked) {
            return std::unexpected{checked.error()};
        }
        return new_block(target, request->condition);
    }
    if (const auto* request = std::get_if<ChainBranchRequest>(&block)) {
        if (request->chain >= target.chains.size()) {
            return refused(QT_TRANSLATE_NOOP("ConditionEdits", "%1 has no such block"), target.name);
        }
        if (request->condition) {
            if (auto checked = check_condition(*request->condition, project); !checked) {
                return std::unexpected{checked.error()};
            }
        }
        return chain_branch(target, request->chain, request->condition);
    }
    return std::nullopt;
}

std::expected<Target, std::string> editable_value_target(const PendingProject& pending, std::string_view name,
                                                         SettingCategory category, std::size_t index) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "There is no target %1"), name);
    }
    if (target->external) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "%1 is not part of the project and cannot be edited"),
                       name);
    }
    const auto& values = values_of(target->declared, category);
    if (index >= values.size()) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "%1 has no such value"), name);
    }
    if (values[index].call.lock != CallLock::None) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The value %1 is locked: it is kept as written"),
                       values[index].value);
    }
    return *std::move(target);
}

std::expected<std::size_t, std::string> editable_directory(const Project& project, std::string_view source_path) {
    const auto& directories = project.directories();
    const auto found = std::ranges::find(directories, source_path, &Directory::source_path);
    if (found == directories.end()) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "There is no directory %1"), source_path);
    }
    if (!found->parent) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The top-level directory cannot have a condition"));
    }
    if (found->external) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "%1 is not part of the project and cannot be edited"),
                       source_path);
    }
    if (!found->condition_editable) {
        return refused(QT_TRANSLATE_NOOP("ConditionEdits", "The condition of %1 is kept as written"), source_path);
    }
    return static_cast<std::size_t>(found - directories.begin());
}

}  // namespace

EditResult set_condition(const PendingProject& pending, std::string_view name, SettingCategory category,
                         std::size_t index, const ConditionRequest& request) {
    auto target = editable_value_target(pending, name, category, index);
    if (!target) {
        return std::unexpected{target.error()};
    }
    if (auto checked = check_configuration(request.configuration); !checked) {
        return std::unexpected{checked.error()};
    }
    const auto branch = place(*target, request.block, pending.project);
    if (!branch) {
        return std::unexpected{branch.error()};
    }
    auto& value = values_of(target->declared, category)[index];
    value.branch = *branch;
    value.configuration = request.configuration;

    auto result = pending;
    auto targets = pending.project.targets();
    std::ranges::replace_if(targets, [&](const Target& old) { return old.name == target->name; }, *target);
    result.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    result.changed_targets.insert(target->name);
    return result;
}

EditResult set_directory_condition(const PendingProject& pending, std::string_view source_path,
                                   const std::optional<cmake::BlockCondition>& condition) {
    const auto index = editable_directory(pending.project, source_path);
    if (!index) {
        return std::unexpected{index.error()};
    }
    if (condition) {
        if (auto checked = check_condition(*condition, pending.project); !checked) {
            return std::unexpected{checked.error()};
        }
    }
    auto directories = pending.project.directories();
    directories[*index].condition = condition;
    auto result = pending;
    result.project = pending.project.with_targets(std::move(directories), pending.project.targets());
    result.changed_directories.insert(std::string{source_path});
    return result;
}

}  // namespace agentic_cmake::tool
