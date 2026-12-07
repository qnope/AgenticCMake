#include "tool/condition_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include "cmake/block_condition.h"
#include "cmake/call_extent.h"
#include "cmake/call_format.h"
#include "cmake/command_parser.h"
#include "cmake/condition_blocks.h"
#include "cmake/kept_lines.h"
#include "cmake/option_edit.h"
#include "cmake/precompile_call.h"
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

// The `target_precompile_headers` call of the unlocked headers or reuse of the branch `branch` of a target.
std::string precompile_call(const Target& target, const std::optional<model::ChainBranch>& branch) {
    const auto& reuses = target.declared.precompile_reuse;
    const auto reuse = std::ranges::find_if(
        reuses, [&](const SettingValue& value) { return is_unlocked(value) && value.branch == branch; });
    return cmake::precompile_call(target.name, call_values(target.declared.precompile_headers, branch),
                                  reuse == reuses.end() ? std::string_view{} : std::string_view{reuse->value});
}

// The `target_*` calls of the unlocked values of the branch `branch` of a target, in the written order.
std::vector<std::string> branch_calls(const Target& target, const std::optional<model::ChainBranch>& branch) {
    const auto& declared = target.declared;
    const std::array<std::pair<std::string_view, const std::vector<SettingValue>*>, 7> categories{{
        {"target_sources", &declared.sources},
        {"target_include_directories", &declared.include_directories},
        {"target_compile_definitions", &declared.compile_definitions},
        {"target_compile_options", &declared.compile_options},
        {"target_compile_features", &declared.compile_features},
        {"target_precompile_headers", &declared.precompile_headers},
        {"target_link_libraries", &declared.links},
    }};
    std::vector<std::string> calls;
    for (const auto& [command, values] : categories) {
        auto call = values == &declared.precompile_headers
                        ? precompile_call(target, branch)
                        : cmake::target_call(command, target.name, call_values(*values, branch));
        if (!call.empty()) {
            calls.push_back(std::move(call));
        }
    }
    return calls;
}

// The block of the chain `chain` of a target, each branch with its `kept` text (the lines written back as they
// are) first; empty when nothing is left in it.
std::string chain_block(const Target& target, std::size_t chain, const std::vector<std::string>& kept = {}) {
    cmake::BranchCalls calls;
    for (std::size_t branch = 0; branch < target.chains[chain].size(); ++branch) {
        auto& branch_texts = calls.emplace_back();
        if (branch < kept.size() && !kept[branch].empty()) {
            branch_texts.push_back(kept[branch]);
        }
        std::ranges::move(branch_calls(target, model::ChainBranch{.chain = chain, .branch = branch}),
                          std::back_inserter(branch_texts));
    }
    return cmake::condition_block_text(target.chains[chain], calls);
}

// Calls `visit` with each declared value of `target`, its aliases and precompiled headers included.
template <class Visit>
void for_each_value(const Target& target, Visit visit) {
    for (const auto* values : {&target.declared.sources, &target.declared.include_directories,
                               &target.declared.compile_definitions, &target.declared.compile_options,
                               &target.declared.compile_features, &target.declared.links, &target.declared.aliases,
                               &target.declared.precompile_headers, &target.declared.precompile_reuse}) {
        std::ranges::for_each(*values, visit);
    }
}

// Whether `value`, a value of `loaded`, is written by an unlocked call of its definition file.
bool in_unlocked_call(const Target& loaded, const SettingValue& value) {
    return is_unlocked(value) && value.call.file == loaded.definition_file && value.call.line > 0;
}

// The 1-based lines of `text` covered by the unlocked calls of `loaded` in its definition file.
std::set<int> unlocked_call_lines(const Target& loaded, std::string_view text) {
    std::set<int> lines;
    for_each_value(loaded, [&](const SettingValue& value) {
        if (in_unlocked_call(loaded, value)) {
            for (int line = value.call.line; line <= cmake::call_last_line(text, value.call.line).value_or(0);
                 ++line) {
                lines.insert(line);
            }
        }
    });
    return lines;
}

// The kept text of each branch of `chain`, read in `text`: see cmake::kept_lines.
std::vector<std::string> kept_texts(const model::ChainLines& chain, std::string_view text,
                                    const std::set<int>& unlocked) {
    std::vector<std::string> kept;
    for (const auto& body : chain.bodies) {
        kept.push_back(cmake::kept_lines(text, {.first_line = body.first_line, .last_line = body.last_line},
                                         unlocked));
    }
    return kept;
}

// Whether a chain of `edited` comes from the chain `chain` read in the file: a chain removed by an edit (an `if`
// left with no term) does not.
bool has_chain(const Target& edited, const model::ChainLines& chain) {
    return std::ranges::any_of(edited.chain_lines, [&](const model::ChainLines& other) {
        return other.file == chain.file && other.first_line == chain.first_line;
    });
}

// The lines read for the chain `chain` of `edited` in its definition file; none for a chain added by an edit.
const model::ChainLines* read_lines(const Target& edited, std::size_t chain) {
    const bool read = chain < edited.chain_lines.size() && edited.chain_lines[chain].file == edited.definition_file;
    return read ? &edited.chain_lines[chain] : nullptr;
}

// Writes the block of each chain of `edited` in `rewrite`: a chain read in the file at its place, with its kept
// lines and the comment above it (the range of the chain then starts at the comment), a chain added by an edit
// after the unconditional calls.
void write_chains(const Target& edited, std::string_view text, const std::set<int>& unlocked,
                  TargetRewrite& rewrite) {
    for (std::size_t chain = 0; chain < edited.chains.size(); ++chain) {
        const auto* read = read_lines(edited, chain);
        auto block = chain_block(edited, chain, read ? kept_texts(*read, text, unlocked) : std::vector<std::string>{});
        if (block.empty()) {
            continue;
        }
        if (!read) {
            rewrite.calls.push_back(std::move(block));
            continue;
        }
        auto first_line = read->first_line;
        if (const auto comment = cmake::comment_above(text, read->first_line)) {
            block = comment->text + "\n" + block;
            first_line = comment->first_line;
            std::ranges::replace_if(
                rewrite.lines.chain_ranges,
                [&](const cmake::LineRange& range) { return range.first_line == read->first_line; },
                cmake::LineRange{.first_line = first_line, .last_line = read->last_line});
        }
        rewrite.placed.push_back({.line = first_line, .text = std::move(block)});
    }
}

// Moves the comment lines directly above each unconditional call of `rewrite` in `text` above the new call of the
// same command, when there is one (the comment lines are then removed with the call).
void move_call_comments(std::string_view text, TargetRewrite& rewrite) {
    const auto commands = cmake::parse_commands(text);
    for (const int line : rewrite.lines.call_lines) {
        const auto call = std::ranges::find(commands, line, &cmake::CommandCall::line);
        const auto comment = cmake::comment_above(text, line);
        if (call == commands.end() || !comment) {
            continue;
        }
        const auto target = std::ranges::find(rewrite.calls, std::string_view{call->name}, cmake::call_command);
        if (target != rewrite.calls.end()) {
            *target = comment->text + "\n" + *target;
            rewrite.lines.chain_ranges.push_back({.first_line = comment->first_line, .last_line = line - 1});
        }
    }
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

TargetRewrite target_rewrite(const Target& loaded, const Target& edited, std::string_view text) {
    const auto unlocked = unlocked_call_lines(loaded, text);
    TargetRewrite rewrite{.lines = target_call_lines(loaded), .calls = branch_calls(edited, std::nullopt)};
    move_call_comments(text, rewrite);
    write_chains(edited, text, unlocked, rewrite);
    for (const auto& chain : loaded.chain_lines) {
        if (chain.file == loaded.definition_file && !chain.bodies.empty() && !has_chain(edited, chain)) {
            if (auto kept = kept_texts(chain, text, unlocked).front(); !kept.empty()) {
                rewrite.calls.push_back(std::move(kept));
            }
        }
    }
    return rewrite;
}

cmake::TargetCallLines target_call_lines(const Target& loaded) {
    std::set<int> lines;
    for_each_value(loaded, [&](const SettingValue& value) {
        if (in_unlocked_call(loaded, value) && !value.branch && value.call.line != loaded.definition_line) {
            lines.insert(value.call.line);
        }
    });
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
