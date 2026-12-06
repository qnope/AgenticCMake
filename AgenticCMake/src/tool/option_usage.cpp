#include "tool/option_usage.h"

#include <QCoreApplication>

#include <cstddef>
#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>

#include "model/pending_project.h"
#include "tool/option_edits.h"

namespace agentic_cmake::tool {

namespace {

// Every text is translated in the context "OptionUsage"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "OptionUsage";

QString translated(const char* text) {
    return QCoreApplication::translate(Context, text);
}

QString qt_text(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::string joined(const std::vector<std::string>& texts, std::string_view separator) {
    std::string text;
    for (std::size_t index = 0; index < texts.size(); ++index) {
        if (index > 0) text += separator;
        text += texts[index];
    }
    return text;
}

// The condition and the removed values of what uses the option, once the change is made.
struct Usage {
    std::vector<std::string> conditions{};
    std::vector<std::string> removed_values{};
};

std::string condition_text(const cmake::ChainConditions& chain, std::optional<std::size_t> branch) {
    auto text = cmake::condition_column_text(chain, branch, std::nullopt);
    return text.empty() ? translated(QT_TRANSLATE_NOOP("OptionUsage", "no condition")).toStdString() : text;
}

std::string condition_text(const std::optional<cmake::BlockCondition>& condition) {
    return condition ? cmake::block_condition_text(*condition) : condition_text({}, std::nullopt);
}

std::string usage_line(std::string_view where, const Usage& usage) {
    auto line = translated(QT_TRANSLATE_NOOP("OptionUsage", "%1: %2"))
                    .arg(qt_text(where), qt_text(joined(usage.conditions, "; ")));
    if (!usage.removed_values.empty()) {
        line = translated(QT_TRANSLATE_NOOP("OptionUsage", "%1 (removes %2)"))
                   .arg(line, qt_text(joined(usage.removed_values, ", ")));
    }
    return line.toStdString();
}

std::vector<std::string> values_of_branches_after(const TargetSettings& settings, std::size_t chain,
                                                  std::size_t branch) {
    std::vector<std::string> values;
    for (const auto* category : {&settings.links, &settings.compile_features, &settings.compile_definitions,
                                 &settings.include_directories, &settings.compile_options, &settings.sources}) {
        for (const auto& value : *category) {
            if (value.branch && value.branch->chain == chain && value.branch->branch > branch) {
                values.push_back(value.value);
            }
        }
    }
    return values;
}

// The usage of the option `name` by the chain `chain` of `target` once it is deleted.
void add_delete_usage(Usage& usage, const Target& target, std::size_t chain, std::string_view name) {
    const auto& before = target.chains[chain];
    const auto cut = chain_without_option(before, name);
    for (std::size_t branch = 0; branch < before.size(); ++branch) {
        if (!uses_option(before[branch], name) || (cut.always_true && branch > *cut.always_true)) continue;
        usage.conditions.push_back(cut.always_true == 0 ? condition_text({}, std::nullopt)
                                                        : condition_text(cut.chain, branch));
    }
    if (cut.always_true) {
        std::ranges::copy(values_of_branches_after(target.declared, chain, *cut.always_true),
                          std::back_inserter(usage.removed_values));
    }
}

void add_rename_usage(Usage& usage, const cmake::ChainConditions& before, std::string_view name,
                      std::string_view new_name) {
    const auto after = chain_with_option_renamed(before, name, new_name);
    for (std::size_t branch = 0; branch < before.size(); ++branch) {
        if (uses_option(before[branch], name)) usage.conditions.push_back(condition_text(after, branch));
    }
}

using TargetUsage = std::function<void(Usage&, const Target&, std::size_t chain)>;
using ConditionAfter = std::function<std::optional<cmake::BlockCondition>(const cmake::BlockCondition&)>;

std::vector<std::string> usage_report(const PendingProject& pending, std::string_view name,
                                      const TargetUsage& target_usage, const ConditionAfter& condition_after,
                                      const std::vector<LockedUse>& locked_uses) {
    std::vector<std::string> lines;
    for (const auto& target : pending.project.targets()) {
        Usage usage;
        for (std::size_t chain = 0; chain < target.chains.size(); ++chain) target_usage(usage, target, chain);
        if (!usage.conditions.empty()) lines.push_back(usage_line(target.name, usage));
    }
    for (const auto& directory : pending.project.directories()) {
        if (!uses_option(directory.condition, name)) continue;
        const Usage usage{.conditions = {condition_text(condition_after(*directory.condition))}};
        lines.push_back(usage_line(directory.source_path, usage));
    }
    for (const auto& use : locked_uses) {
        lines.push_back(translated(QT_TRANSLATE_NOOP("OptionUsage", "%1:%2: not changed"))
                            .arg(qt_text(use.file))
                            .arg(use.line)
                            .toStdString());
    }
    return lines;
}

}  // namespace

std::vector<std::string> delete_usage_report(const PendingProject& pending, std::string_view name,
                                             const std::vector<LockedUse>& locked_uses) {
    return usage_report(
        pending, name,
        [&](Usage& usage, const Target& target, std::size_t chain) { add_delete_usage(usage, target, chain, name); },
        [&](const cmake::BlockCondition& condition) { return condition_without_option(condition, name); },
        locked_uses);
}

std::vector<std::string> rename_usage_report(const PendingProject& pending, std::string_view name,
                                             std::string_view new_name, const std::vector<LockedUse>& locked_uses) {
    return usage_report(
        pending, name,
        [&](Usage& usage, const Target& target, std::size_t chain) {
            add_rename_usage(usage, target.chains[chain], name, new_name);
        },
        [&](const cmake::BlockCondition& condition) {
            return std::optional{chain_with_option_renamed({condition}, name, new_name).front()};
        },
        locked_uses);
}

}  // namespace agentic_cmake::tool
