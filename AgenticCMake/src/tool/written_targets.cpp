#include "tool/written_targets.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "cmake/command_parser.h"
#include "model/project.h"

namespace agentic_cmake::tool {

namespace {

using Calls = std::vector<cmake::CommandCall>;

bool is_add_call(const cmake::CommandCall& call) {
    return (call.name == "add_executable" || call.name == "add_library") && !call.arguments.empty();
}

bool names_target(const cmake::CommandCall& call, std::string_view target) {
    return !call.arguments.empty() && call.arguments.front().value == target;
}

// The line of the first call of `target` for which `matches` is true, from `first_line` on; nothing when none.
template <class Predicate>
std::optional<int> first_call_line(const Calls& calls, std::string_view target, int first_line, Predicate matches) {
    const auto found = std::ranges::find_if(calls, [&](const cmake::CommandCall& call) {
        return call.line >= first_line && names_target(call, target) && matches(call);
    });
    return found == calls.end() ? std::nullopt : std::optional{found->line};
}

// Gives the values with no call line the line of the first `command` call of the target in its definition file.
void locate_values(std::vector<SettingValue>& values, std::string_view command, const Target& target,
                   const Calls& calls) {
    const auto line = first_call_line(calls, target.name, target.definition_line,
                                      [&](const cmake::CommandCall& call) { return call.name == command; });
    if (!line) {
        return;
    }
    for (auto& value : values) {
        if (value.call.line == 0) {
            value.call.file = target.definition_file;
            value.call.line = *line;
        }
    }
}

Target located(Target target, const Calls& calls) {
    const auto add_line = first_call_line(calls, target.name, 1, is_add_call);
    if (!add_line) {
        return target;
    }
    target.definition_line = *add_line;
    auto& declared = target.declared;
    const std::array<std::pair<std::string_view, std::vector<SettingValue>*>, 6> categories{{
        {"target_sources", &declared.sources},
        {"target_include_directories", &declared.include_directories},
        {"target_compile_definitions", &declared.compile_definitions},
        {"target_compile_options", &declared.compile_options},
        {"target_compile_features", &declared.compile_features},
        {"target_link_libraries", &declared.links},
    }};
    for (const auto& [command, values] : categories) {
        locate_values(*values, command, target, calls);
    }
    return target;
}

bool is_cmake_file(const std::string& path) {
    const std::filesystem::path file{path};
    return file.filename() == "CMakeLists.txt" || file.extension() == ".cmake";
}

// The number of `add_*` calls of each target name in `text`.
std::map<std::string, int, std::less<>> definition_counts(std::string_view text) {
    std::map<std::string, int, std::less<>> counts;
    for (const auto& call : cmake::parse_commands(text)) {
        if (is_add_call(call)) {
            ++counts[call.arguments.front().value];
        }
    }
    return counts;
}

std::string defined_twice(const std::string& target, const std::string& path) {
    return QCoreApplication::translate("ProjectWriter", "The target %1 would be defined more than once in %2")
        .arg(QString::fromStdString(target), QString::fromStdString(path))
        .toStdString();
}

}  // namespace

Project with_written_lines(const Project& project, const ReadFile& read) {
    auto targets = project.targets();
    for (auto& target : targets) {
        if (target.external || target.definition_line > 0) {
            continue;
        }
        if (const auto text = read(target.definition_file)) {
            target = located(std::move(target), cmake::parse_commands(*text));
        }
    }
    return Project{project.directories(), std::move(targets), project.aliases()};
}

std::expected<void, std::string> check_single_definitions(const std::vector<FileChange>& changes) {
    for (const auto& change : changes | std::views::filter([](const FileChange& change) {
                                  return is_cmake_file(change.path);
                              })) {
        const auto old_counts = definition_counts(change.old_text.value_or(""));
        for (const auto& [target, count] : definition_counts(change.new_text)) {
            const auto old_count = old_counts.contains(target) ? old_counts.find(target)->second : 0;
            if (count > 1 && count > old_count) {
                return std::unexpected{defined_twice(target, change.path)};
            }
        }
    }
    return {};
}

}  // namespace agentic_cmake::tool
