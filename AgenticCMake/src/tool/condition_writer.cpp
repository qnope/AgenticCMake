#include "tool/condition_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include "cmake/block_condition.h"
#include "cmake/call_format.h"
#include "cmake/condition_blocks.h"
#include "cmake/option_edit.h"
#include "cmake/subdirectory_condition.h"
#include "cmake/target_rewrite.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/project_workspace.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view TopLevelFile = "CMakeLists.txt";

bool is_unlocked(const SettingValue& value) { return value.call.lock == CallLock::None; }

std::vector<std::string>& values_of(cmake::CallValues& values, Visibility visibility) {
    switch (visibility) {
    case Visibility::Public:
        return values.public_values;
    case Visibility::Private:
        return values.private_values;
    case Visibility::Interface:
        return values.interface_values;
    case Visibility::None:
        break;
    }
    return values.no_visibility;
}

// The call values of the unlocked values of the branch `branch` (none: the unconditional values).
cmake::CallValues call_values(const std::vector<SettingValue>& values,
                              const std::optional<model::ChainBranch>& branch) {
    cmake::CallValues result;
    for (const auto& value : values) {
        if (is_unlocked(value) && value.branch == branch) {
            values_of(result, value.visibility)
                .push_back(cmake::configured_value_text({.value = value.value, .configuration = value.configuration}));
        }
    }
    return result;
}

// The `target_*` calls of the unlocked values of the branch `branch` of a target, in the written order.
std::vector<std::string> branch_calls(const Target& target, const std::optional<model::ChainBranch>& branch) {
    const auto& declared = target.declared;
    const std::array<std::pair<std::string_view, const std::vector<SettingValue>*>, 6> categories{{
        {"target_sources", &declared.sources},
        {"target_include_directories", &declared.include_directories},
        {"target_compile_definitions", &declared.compile_definitions},
        {"target_compile_options", &declared.compile_options},
        {"target_compile_features", &declared.compile_features},
        {"target_link_libraries", &declared.links},
    }};
    std::vector<std::string> calls;
    for (const auto& [command, values] : categories) {
        if (auto call = cmake::target_call(command, target.name, call_values(*values, branch)); !call.empty()) {
            calls.push_back(std::move(call));
        }
    }
    return calls;
}

// The block of the chain `chain` of a target; empty when no value is left in it.
std::string chain_block(const Target& target, std::size_t chain) {
    cmake::BranchCalls calls;
    for (std::size_t branch = 0; branch < target.chains[chain].size(); ++branch) {
        calls.push_back(branch_calls(target, model::ChainBranch{.chain = chain, .branch = branch}));
    }
    return cmake::condition_block_text(target.chains[chain], calls);
}

bool same_call(const model::DeclaredOption& left, const model::DeclaredOption& right) {
    return left.file == right.file && left.line == right.line;
}

cmake::OptionCall option_call(const model::DeclaredOption& option) {
    return {.name = option.name, .help = option.help, .default_on = option.default_on};
}

std::string directory_file(const std::string& source_path) {
    return (std::filesystem::path{source_path} / TopLevelFile).lexically_normal().generic_string();
}

}  // namespace

std::vector<std::string> target_calls(const Target& target) {
    auto calls = branch_calls(target, std::nullopt);
    for (std::size_t chain = 0; chain < target.chains.size(); ++chain) {
        if (auto block = chain_block(target, chain); !block.empty()) {
            calls.push_back(std::move(block));
        }
    }
    return calls;
}

cmake::TargetCallLines target_call_lines(const Target& loaded) {
    std::set<int> lines;
    for (const auto* values : {&loaded.declared.sources, &loaded.declared.include_directories,
                               &loaded.declared.compile_definitions, &loaded.declared.compile_options,
                               &loaded.declared.compile_features, &loaded.declared.links}) {
        for (const auto& value : *values) {
            if (is_unlocked(value) && !value.branch && value.call.file == loaded.definition_file &&
                value.call.line > 0 && value.call.line != loaded.definition_line) {
                lines.insert(value.call.line);
            }
        }
    }
    cmake::TargetCallLines result{.add_line = loaded.definition_line, .call_lines = {lines.begin(), lines.end()},
                                  .chain_ranges = {}};
    for (const auto& chain : loaded.chain_lines | std::views::filter([&](const model::ChainLines& chain) {
                                 return chain.file == loaded.definition_file;
                             })) {
        result.chain_ranges.push_back({.first_line = chain.first_line, .last_line = chain.last_line});
    }
    return result;
}

void rewrite_options(const Project& loaded, const Project& pending, ProjectWorkspace& workspace) {
    for (const auto& option : loaded.options()) {
        if (option.file.empty() || !option.editable) {
            continue;
        }
        const auto edited = std::ranges::find_if(
            pending.options(), [&](const model::DeclaredOption& other) { return same_call(other, option); });
        if (edited == pending.options().end()) {
            workspace.file(option.file).replace_option(option.line, std::nullopt);
        } else if (option_call(*edited) != option_call(option)) {
            workspace.file(option.file).replace_option(option.line, option_call(*edited));
        }
    }
}

void add_new_options(const Project& pending, ProjectWorkspace& workspace) {
    for (const auto& option : pending.options()) {
        if (option.file.empty()) {
            auto& top = workspace.file(std::string{TopLevelFile});
            top.set_text(cmake::add_option(top.text(), option_call(option)));
        }
    }
}

void write_directory_conditions(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    const auto& directories = pending.project.directories();
    for (const auto& directory : directories) {
        if (!pending.changed_directories.contains(directory.source_path) || !directory.parent) {
            continue;
        }
        const auto was = std::ranges::find(loaded.directories(), directory.source_path, &Directory::source_path);
        if (was != loaded.directories().end() && was->condition == directory.condition) {
            continue;
        }
        const auto& parent = directories.at(*directory.parent);
        const auto name = std::filesystem::path{directory.source_path}
                              .lexically_relative(parent.source_path)
                              .generic_string();
        auto& file = workspace.file(directory_file(parent.source_path));
        file.set_text(cmake::set_subdirectory_condition(file.text(), name, directory.condition));
    }
}

}  // namespace agentic_cmake::tool
