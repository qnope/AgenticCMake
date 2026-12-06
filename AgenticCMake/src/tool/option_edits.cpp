#include "tool/option_edits.h"

#include <QCoreApplication>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace agentic_cmake::tool {

namespace {

// Every message is translated in the context "OptionEdits"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "OptionEdits";

std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate(Context, text).toStdString()};
}

std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    return std::unexpected{QCoreApplication::translate(Context, text)
                               .arg(QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size())))
                               .toStdString()};
}

bool is_name_character(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || character == '_';
}

std::expected<model::DeclaredOption, std::string> editable_option(const Project& project, std::string_view name) {
    const auto option = project.find_option(name);
    if (!option) {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "There is no option %1"), name);
    }
    if (!option->editable) {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "The option %1 is locked: it is kept as written"), name);
    }
    return *option;
}

bool is_empty(const cmake::BlockCondition& condition) {
    return !condition.option && !condition.compiler && !condition.platform;
}

void remove_option_term(std::optional<cmake::BlockCondition>& condition, std::string_view name) {
    if (uses_option(condition, name)) condition->option.reset();
}

// Cuts the values of `chain` as `cut` says: the values of the dropped branches are removed and, when the whole
// chain is dropped, the values of its `if` become unconditional and the later chains are renumbered.
void cut_values(model::TargetSettings& settings, std::size_t chain, const ChainWithoutOption& cut) {
    const bool chain_dropped = cut.always_true == 0;
    for (auto* values : {&settings.links, &settings.compile_features, &settings.compile_definitions,
                         &settings.include_directories, &settings.compile_options, &settings.sources}) {
        std::erase_if(*values, [&](const SettingValue& value) {
            return value.branch && value.branch->chain == chain && value.branch->branch > *cut.always_true;
        });
        for (auto& value : *values) {
            if (!chain_dropped || !value.branch || value.branch->chain < chain) continue;
            if (value.branch->chain == chain) {
                value.branch.reset();
            } else {
                --value.branch->chain;
            }
        }
    }
}

Target target_without_option(Target target, std::string_view name) {
    for (std::size_t index = target.chains.size(); index-- > 0;) {
        auto cut = chain_without_option(target.chains[index], name);
        if (cut.always_true) cut_values(target.declared, index, cut);
        if (cut.always_true == 0) {
            target.chains.erase(target.chains.begin() + static_cast<std::ptrdiff_t>(index));
            if (index < target.chain_lines.size()) {
                target.chain_lines.erase(target.chain_lines.begin() + static_cast<std::ptrdiff_t>(index));
            }
        } else {
            target.chains[index] = std::move(cut.chain);
            if (cut.always_true && index < target.chain_lines.size()) {
                auto& bodies = target.chain_lines[index].bodies;
                bodies.resize(std::min(bodies.size(), *cut.always_true + 1));
            }
        }
    }
    return target;
}

Target target_with_option_renamed(Target target, std::string_view name, std::string_view new_name) {
    for (auto& chain : target.chains) chain = chain_with_option_renamed(std::move(chain), name, new_name);
    return target;
}

// The pending project with `change` applied to every target and every directory condition; the ones that
// change are marked changed.
template <class TargetChange, class ConditionChange>
PendingProject with_conditions_changed(PendingProject pending, TargetChange change_target,
                                       ConditionChange change_condition) {
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        auto changed = change_target(target);
        if (changed.chains != target.chains) pending.changed_targets.insert(target.name);
        target = std::move(changed);
    }
    auto directories = pending.project.directories();
    for (auto& directory : directories) {
        auto condition = change_condition(directory.condition);
        if (condition != directory.condition) pending.changed_directories.insert(directory.source_path);
        directory.condition = std::move(condition);
    }
    pending.project = pending.project.with_targets(std::move(directories), std::move(targets));
    return pending;
}

PendingProject with_options(PendingProject pending, std::vector<model::DeclaredOption> options) {
    pending.project = pending.project.with_options(std::move(options));
    return pending;
}

}  // namespace

std::expected<void, std::string> check_option_name(const Project& project, std::string_view name,
                                                   std::string_view own_name) {
    if (name.empty()) {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "The name of an option cannot be empty"));
    }
    if (!std::ranges::all_of(name, is_name_character)) {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "The name %1 may hold only letters, digits and _"), name);
    }
    if (name.front() >= '0' && name.front() <= '9') {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "The name %1 cannot start with a digit"), name);
    }
    if (name != own_name && project.find_option(name)) {
        return refused(QT_TRANSLATE_NOOP("OptionEdits", "There is already an option %1"), name);
    }
    return {};
}

EditResult create_option(const PendingProject& pending, const cmake::OptionCall& option) {
    if (auto checked = check_option_name(pending.project, option.name); !checked) {
        return std::unexpected{checked.error()};
    }
    auto options = pending.project.options();
    options.push_back({.name = option.name, .help = option.help, .default_on = option.default_on, .editable = true});
    return with_options(pending, std::move(options));
}

EditResult edit_option(const PendingProject& pending, std::string_view name, const cmake::OptionCall& option) {
    auto declared = editable_option(pending.project, name);
    if (!declared) {
        return std::unexpected{declared.error()};
    }
    if (auto checked = check_option_name(pending.project, option.name, name); !checked) {
        return std::unexpected{checked.error()};
    }
    auto result = with_conditions_changed(
        pending, [&](const Target& target) { return target_with_option_renamed(target, name, option.name); },
        [&](std::optional<cmake::BlockCondition> condition) {
            if (uses_option(condition, name)) condition->option->name = option.name;
            return condition;
        });
    auto options = result.project.options();
    auto& changed = *std::ranges::find(options, name, &model::DeclaredOption::name);
    changed.name = option.name;
    changed.help = option.help;
    changed.default_on = option.default_on;
    return with_options(std::move(result), std::move(options));
}

EditResult delete_option(const PendingProject& pending, std::string_view name) {
    if (auto declared = editable_option(pending.project, name); !declared) {
        return std::unexpected{declared.error()};
    }
    auto result = with_conditions_changed(
        pending, [&](const Target& target) { return target_without_option(target, name); },
        [&](const std::optional<cmake::BlockCondition>& condition) {
            return condition ? condition_without_option(*condition, name) : std::nullopt;
        });
    auto options = result.project.options();
    std::erase_if(options, [&](const model::DeclaredOption& option) { return option.name == name; });
    return with_options(std::move(result), std::move(options));
}

std::optional<cmake::BlockCondition> condition_without_option(cmake::BlockCondition condition,
                                                              std::string_view name) {
    const bool tests_it = condition.option && condition.option->name == name;
    cmake::BlockCondition kept{.option = tests_it ? std::nullopt : std::move(condition.option),
                               .compiler = std::move(condition.compiler),
                               .platform = std::move(condition.platform)};
    if (is_empty(kept)) return std::nullopt;
    return std::optional<cmake::BlockCondition>{std::in_place, std::move(kept)};
}

bool uses_option(const std::optional<cmake::BlockCondition>& condition, std::string_view name) {
    return condition && condition->option && condition->option->name == name;
}

cmake::ChainConditions chain_with_option_renamed(cmake::ChainConditions chain, std::string_view name,
                                                 std::string_view new_name) {
    for (auto& condition : chain) {
        if (uses_option(condition, name)) condition->option->name = new_name;
    }
    return chain;
}

ChainWithoutOption chain_without_option(cmake::ChainConditions chain, std::string_view name) {
    for (std::size_t index = 0; index < chain.size(); ++index) {
        if (!uses_option(chain[index], name)) continue;
        remove_option_term(chain[index], name);
        if (!is_empty(*chain[index])) continue;
        if (index == 0) return {.chain = {}, .always_true = 0};
        chain.resize(index + 1);
        chain[index].reset();
        return {.chain = std::move(chain), .always_true = index};
    }
    return {.chain = std::move(chain)};
}

}  // namespace agentic_cmake::tool
