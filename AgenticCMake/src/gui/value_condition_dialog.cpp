#include "gui/value_condition_dialog.h"

#include <algorithm>
#include <type_traits>
#include <utility>

#include <QCoreApplication>

#include "model/project.h"

namespace agentic_cmake::gui {

namespace {

using cmake::BlockCondition;
using tool::ConditionRequest;

// Every text is translated in the context "ValueConditionDialog"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "ValueConditionDialog";

std::string translated(const char* text) { return QCoreApplication::translate(Context, text).toStdString(); }

const std::vector<model::SettingValue>& values_of(const model::TargetSettings& settings,
                                                  model::SettingCategory category) {
    switch (category) {
    case model::SettingCategory::Sources: return settings.sources;
    case model::SettingCategory::IncludeDirectories: return settings.include_directories;
    case model::SettingCategory::CompileDefinitions: return settings.compile_definitions;
    case model::SettingCategory::CompileOptions: return settings.compile_options;
    case model::SettingCategory::CompileFeatures: return settings.compile_features;
    case model::SettingCategory::Aliases: return settings.aliases;
    case model::SettingCategory::PrecompileHeaders: return settings.precompile_headers;
    case model::SettingCategory::Links: break;
    }
    return settings.links;
}

std::vector<std::string> option_names(const model::Project& project) {
    std::vector<std::string> names;
    for (const auto& option : project.options()) {
        names.push_back(option.name);
    }
    return names;
}

// The request that keeps the value at its place: its branch (an `elseif` with the condition of its branch,
// which joins this branch, or the `else`) and its configuration term.
ConditionRequest current_request(const model::Target& target, const model::SettingValue& value) {
    ConditionRequest request{.configuration = value.configuration};
    if (value.branch && value.branch->chain < target.chains.size()) {
        const auto& chain = target.chains[value.branch->chain];
        request.block = tool::ChainBranchRequest{
            .chain = value.branch->chain,
            .condition = value.branch->branch < chain.size() ? chain[value.branch->branch] : std::nullopt};
    }
    return request;
}

ValueConditionContent value_content(const model::Project& project, const ValueSubject& subject) {
    ValueConditionContent content{.mode = ConditionMode::Value, .options = option_names(project)};
    if (const auto target = project.find_target(subject.target)) {
        content.chains = target->chains;
        const auto& values = values_of(target->declared, subject.category);
        if (subject.index < values.size()) {
            content.current = current_request(*target, values[subject.index]);
        }
    }
    return content;
}

ValueConditionContent directory_content(const model::Project& project, const DirectorySubject& subject) {
    ValueConditionContent content{.mode = ConditionMode::Directory, .options = option_names(project)};
    const auto& directories = project.directories();
    const auto found = std::ranges::find(directories, subject.source_path, &model::Directory::source_path);
    if (found != directories.end() && found->condition) {
        content.current.block = tool::NewBlock{*found->condition};
    }
    return content;
}

void fill_terms(ConditionForm& form, const BlockCondition& condition) {
    if (condition.option) {
        form.option_term = {.enabled = true, .negated = condition.option->negated};
        form.option = condition.option->name;
    }
    if (condition.compiler) {
        form.compiler_term = {.enabled = true, .negated = condition.compiler->negated};
        form.compilers = condition.compiler->compilers;
    }
    if (condition.platform) {
        form.platform_term = {.enabled = true, .negated = condition.platform->negated};
        form.platforms = condition.platform->platforms;
    }
}

BlockCondition form_condition(const ConditionForm& form) {
    BlockCondition condition;
    if (form.option_term.enabled) {
        condition.option = cmake::OptionTerm{.name = form.option, .negated = form.option_term.negated};
    }
    if (form.compiler_term.enabled) {
        condition.compiler = cmake::CompilerTerm{.compilers = form.compilers, .negated = form.compiler_term.negated};
    }
    if (form.platform_term.enabled) {
        condition.platform = cmake::PlatformTerm{.platforms = form.platforms, .negated = form.platform_term.negated};
    }
    return condition;
}

BlockChoice chosen_block(const ValueConditionContent& content, std::size_t index) {
    const auto choices = block_choices(content);
    return index < choices.size() ? choices[index] : BlockChoice{};
}

}  // namespace

ValueConditionContent condition_content(const model::PendingProject& pending, const ConditionSubject& subject) {
    if (const auto* value = std::get_if<ValueSubject>(&subject)) {
        return value_content(pending.project, *value);
    }
    return directory_content(pending.project, std::get<DirectorySubject>(subject));
}

std::vector<BlockChoice> block_choices(const ValueConditionContent& content) {
    std::vector<BlockChoice> choices{
        {.kind = BlockChoiceKind::None, .label = translated(QT_TRANSLATE_NOOP("ValueConditionDialog", "None"))},
        {.kind = BlockChoiceKind::NewBlock,
         .label = translated(QT_TRANSLATE_NOOP("ValueConditionDialog", "New block"))}};
    if (content.mode == ConditionMode::Directory) {
        return choices;
    }
    for (std::size_t chain = 0; chain < content.chains.size(); ++chain) {
        const auto& first = content.chains[chain];
        const auto if_text = !first.empty() && first.front() ? cmake::block_condition_text(*first.front()) : "";
        const auto label = QCoreApplication::translate(Context, "Branch of block %1 (%2)")
                               .arg(chain + 1)
                               .arg(QString::fromStdString(if_text));
        choices.push_back({.kind = BlockChoiceKind::Branch, .chain = chain, .label = label.toStdString()});
    }
    return choices;
}

std::vector<std::string> branch_choices() {
    return {translated(QT_TRANSLATE_NOOP("ValueConditionDialog", "elseif")),
            translated(QT_TRANSLATE_NOOP("ValueConditionDialog", "else"))};
}

ConditionForm condition_form(const ValueConditionContent& content) {
    ConditionForm form;
    if (const auto* block = std::get_if<tool::NewBlock>(&content.current.block)) {
        form.block = 1;
        fill_terms(form, block->condition);
    } else if (const auto* branch = std::get_if<tool::ChainBranchRequest>(&content.current.block)) {
        form.block = 2 + branch->chain;
        form.branch = branch->condition ? BranchChoice::ElseIf : BranchChoice::Else;
        if (branch->condition) {
            fill_terms(form, *branch->condition);
        }
    }
    if (content.mode == ConditionMode::Value && content.current.configuration) {
        form.configuration_term = {.enabled = true, .negated = content.current.configuration->negated};
        form.configurations = content.current.configuration->configurations;
    }
    return form;
}

ConditionRequest condition_request(const ValueConditionContent& content, const ConditionForm& form) {
    ConditionRequest request;
    const auto choice = chosen_block(content, form.block);
    if (choice.kind == BlockChoiceKind::NewBlock) {
        request.block = tool::NewBlock{form_condition(form)};
    } else if (choice.kind == BlockChoiceKind::Branch) {
        request.block = tool::ChainBranchRequest{
            .chain = choice.chain,
            .condition = form.branch == BranchChoice::ElseIf ? std::optional{form_condition(form)} : std::nullopt};
    }
    if (content.mode == ConditionMode::Value && form.configuration_term.enabled) {
        request.configuration = cmake::ConfigurationTerm{.configurations = form.configurations,
                                                         .negated = form.configuration_term.negated};
    }
    return request;
}

ConditionFieldsEnabled condition_fields_enabled(const ValueConditionContent& content, const ConditionForm& form) {
    const auto kind = chosen_block(content, form.block).kind;
    const bool branch = kind == BlockChoiceKind::Branch;
    return {.branch = branch,
            .terms = kind == BlockChoiceKind::NewBlock || (branch && form.branch == BranchChoice::ElseIf),
            .configuration = content.mode == ConditionMode::Value};
}

ConditionValidation condition_validation(const model::PendingProject& pending, const ConditionSubject& subject,
                                         const ConditionRequest& request) {
    const auto result = std::visit(
        [&](const auto& target) {
            if constexpr (std::is_same_v<std::decay_t<decltype(target)>, ValueSubject>) {
                return tool::set_condition(pending, target.target, target.category, target.index, request);
            } else {
                return tool::set_directory_condition(pending, target.source_path, directory_condition(request));
            }
        },
        subject);
    if (!result) {
        return {.ok_enabled = false, .error = result.error()};
    }
    return {.ok_enabled = true};
}

std::optional<BlockCondition> directory_condition(const ConditionRequest& request) {
    if (const auto* block = std::get_if<tool::NewBlock>(&request.block)) {
        return block->condition;
    }
    return std::nullopt;
}

OptionChoices option_choices(const model::PendingProject& pending, const std::string& selected) {
    OptionChoices choices{.names = option_names(pending.project)};
    const auto found = std::ranges::find(choices.names, selected);
    if (found != choices.names.end()) {
        choices.selected = static_cast<int>(found - choices.names.begin());
    }
    return choices;
}

}  // namespace agentic_cmake::gui
