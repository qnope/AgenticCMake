#include "tool/project_writer.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include "cmake/alias_call.h"
#include "cmake/call_extent.h"
#include "cmake/call_format.h"
#include "cmake/command_parser.h"
#include "cmake/find_package_edit.h"
#include "cmake/target_rewrite.h"
#include "tool/project_workspace.h"
#include "tool/qt_auto_edits.h"
#include "tool/qt_link_edits.h"
#include "tool/written_targets.h"
#include "vcpkg/vcpkg_manifest.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view TopLevelFile = "CMakeLists.txt";
constexpr std::string_view ManifestFile = "vcpkg.json";

bool is_unlocked(const SettingValue& value) { return value.call.lock == CallLock::None; }

cmake::CallValues call_values(const std::vector<SettingValue>& values) {
    cmake::CallValues result;
    for (const auto& value : values | std::views::filter(is_unlocked)) {
        switch (value.visibility) {
        case Visibility::None:
            result.no_visibility.push_back(value.value);
            break;
        case Visibility::Public:
            result.public_values.push_back(value.value);
            break;
        case Visibility::Private:
            result.private_values.push_back(value.value);
            break;
        case Visibility::Interface:
            result.interface_values.push_back(value.value);
            break;
        }
    }
    return result;
}

std::optional<cmake::AddCallType> add_call_type(TargetType type) {
    switch (type) {
    case TargetType::Executable:
        return cmake::AddCallType::Executable;
    case TargetType::StaticLibrary:
        return cmake::AddCallType::StaticLibrary;
    case TargetType::SharedLibrary:
        return cmake::AddCallType::SharedLibrary;
    case TargetType::ModuleLibrary:
        return cmake::AddCallType::ModuleLibrary;
    case TargetType::ObjectLibrary:
        return cmake::AddCallType::ObjectLibrary;
    case TargetType::InterfaceLibrary:
        return cmake::AddCallType::InterfaceLibrary;
    case TargetType::Utility:
        return std::nullopt;
    }
    return std::nullopt;
}

// The alias calls of the unlocked aliases of a target, in the order of its aliases.
std::vector<std::string> alias_calls(const Target& target) {
    std::vector<std::string> calls;
    if (const auto type = add_call_type(target.type)) {
        for (const auto& alias : target.declared.aliases | std::views::filter(is_unlocked)) {
            calls.push_back(cmake::alias_call(alias.value, target.name, *type));
        }
    }
    return calls;
}

// The alias calls of the unlocked aliases and the `target_*` calls of the unlocked values of a target, in the
// written order.
std::vector<std::string> target_calls(const Target& target) {
    const auto& declared = target.declared;
    const std::array<std::pair<std::string_view, const std::vector<SettingValue>*>, 6> categories{{
        {"target_sources", &declared.sources},
        {"target_include_directories", &declared.include_directories},
        {"target_compile_definitions", &declared.compile_definitions},
        {"target_compile_options", &declared.compile_options},
        {"target_compile_features", &declared.compile_features},
        {"target_link_libraries", &declared.links},
    }};
    auto calls = alias_calls(target);
    for (const auto& [command, values] : categories) {
        if (auto call = cmake::target_call(command, target.name, call_values(*values)); !call.empty()) {
            calls.push_back(std::move(call));
        }
    }
    return calls;
}

// The lines `first` to `last` of `text`, without final newline.
std::string text_lines(std::string_view text, int first, int last) {
    std::string result;
    for (int line = 1; !text.empty() && line <= last; ++line) {
        const auto end = text.find('\n');
        if (line >= first) {
            result.append(text.substr(0, end)).append(line < last ? "\n" : "");
        }
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    return result;
}

// True when the call at `line` of `text` is an `add_library` call with no type keyword after the name.
bool written_without_type(std::string_view text, int line) {
    static constexpr std::array<std::string_view, 5> TypeKeywords{"STATIC", "SHARED", "MODULE", "OBJECT",
                                                                    "INTERFACE"};
    const auto calls = cmake::parse_commands(text);
    const auto call = std::ranges::find(calls, line, &cmake::CommandCall::line);
    return call != calls.end() && call->name == "add_library" &&
           (call->arguments.size() < 2 || !std::ranges::contains(TypeKeywords, call->arguments[1].value));
}

// The `add_*` call of a target: written anew when its name and type are editable (with no type keyword when
// `untyped`), else as it was written in `original_text` at its definition line.
std::string add_call_text(const Target& target, std::string_view original_text, bool untyped = false) {
    const auto type = add_call_type(target.type);
    if (target.editable && type) {
        return cmake::add_call(*type, target.name, !untyped);
    }
    const auto first = target.definition_line;
    return text_lines(original_text, first, cmake::call_last_line(original_text, first).value_or(first));
}

// The add_* call line and the unlocked call lines (alias calls included) of a loaded target in its definition file.
cmake::TargetCallLines call_lines(const Target& loaded) {
    std::set<int> lines;
    for (const auto* values : {&loaded.declared.sources, &loaded.declared.include_directories,
                               &loaded.declared.compile_definitions, &loaded.declared.compile_options,
                               &loaded.declared.compile_features, &loaded.declared.links,
                               &loaded.declared.aliases}) {
        for (const auto& value : *values) {
            if (is_unlocked(value) && value.call.file == loaded.definition_file && value.call.line > 0 &&
                value.call.line != loaded.definition_line) {
                lines.insert(value.call.line);
            }
        }
    }
    return {.add_line = loaded.definition_line, .call_lines = {lines.begin(), lines.end()}};
}

bool same_definition(const Target& left, const Target& right) {
    return !left.external && !right.external && left.definition_line > 0 &&
           left.definition_file == right.definition_file && left.definition_line == right.definition_line;
}

std::optional<Target> matching_target(const Project& project, const Target& target) {
    const auto found = std::ranges::find_if(project.targets(), [&](const Target& other) {
        return same_definition(other, target);
    });
    return found == project.targets().end() ? std::nullopt : std::optional{*found};
}

// Rewrites the changed targets of the loaded project and removes the deleted ones.
void rewrite_loaded_targets(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& target : loaded.targets()) {
        if (target.external || target.definition_line <= 0) {
            continue;
        }
        const auto edited = matching_target(pending.project, target);
        if (!edited) {
            workspace.file(target.definition_file).rewrite(call_lines(target), {});
        } else if (pending.changed_targets.contains(edited->name)) {
            auto& file = workspace.file(target.definition_file);
            const auto original_text = file.old_text().value_or("");
            // A library written with no type keyword keeps none while the user does not change its type.
            const auto untyped =
                edited->type == target.type && written_without_type(original_text, target.definition_line);
            auto calls = target_calls(*edited);
            calls.insert(calls.begin(), add_call_text(*edited, original_text, untyped));
            file.rewrite(call_lines(target), calls);
        }
    }
}

std::string directory_file(const Directory& directory) {
    return (std::filesystem::path{directory.source_path} / TopLevelFile).lexically_normal().generic_string();
}

// Appends the new targets to their directory files, and each new directory to its parent file.
void append_new_targets(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    const auto& directories = pending.project.directories();
    for (const auto& target : pending.project.targets()) {
        if (target.external || !pending.changed_targets.contains(target.name) || matching_target(loaded, target)) {
            continue;
        }
        auto calls = target_calls(target);
        calls.insert(calls.begin(), add_call_text(target, ""));
        auto& file = workspace.file(target.definition_file);
        file.set_text(cmake::append_calls(file.text(), calls));
        const auto& directory = directories.at(target.directory);
        if (directory.parent &&
            !std::ranges::contains(loaded.directories(), directory.source_path, &Directory::source_path)) {
            auto& parent = workspace.file(directory_file(directories.at(*directory.parent)));
            const auto name = std::filesystem::path{directory.source_path}.filename().generic_string();
            parent.set_text(cmake::append_subdirectory(parent.text(), name));
        }
    }
}

void create_sources(const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& path : pending.sources_to_create) {
        auto& file = workspace.file(path);
        if (!file.old_text()) {
            file.set_text("");
        }
    }
}

// True when a target of the project links a value for which `links` is true.
template <class Predicate>
bool any_link(const Project& project, Predicate links) {
    return std::ranges::any_of(project.targets(), [&](const Target& target) {
        return std::ranges::any_of(target.declared.links,
                                   [&](const SettingValue& link) { return links(link.value); });
    });
}

std::expected<void, std::string> edit_manifest(WorkingFile& manifest, const vcpkg::ManifestResult& result) {
    if (!result) {
        return std::unexpected{result.error()};
    }
    manifest.set_text(*result);
    return {};
}

std::expected<void, std::string> add_packages(const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& package : pending.packages) {
        if (!any_link(pending.project, [&](std::string_view link) { return link == package.imported_target; })) {
            continue;
        }
        auto& top = workspace.file(std::string{TopLevelFile});
        top.set_text(cmake::add_find_package(top.text(), package.find_package_name));
        auto& manifest = workspace.file(std::string{ManifestFile});
        if (auto edited = edit_manifest(manifest, vcpkg::add_port(manifest.text(), package.port)); !edited) {
            return edited;
        }
    }
    return {};
}

// The package names (`<name>` of `<name>::...`) linked in the project, aliases of its targets and the Qt package
// (written by write_qt_links) left out.
std::set<std::string, std::less<>> linked_packages(const Project& project) {
    std::set<std::string, std::less<>> names;
    any_link(project, [&](std::string_view link) {
        const auto separator = link.find("::");
        if (separator != std::string_view::npos && !project.aliases().contains(link) &&
            link.substr(0, separator) != QtPackage) {
            names.insert(std::string{link.substr(0, separator)});
        }
        return false;
    });
    return names;
}

// The vcpkg port of a find_package name: in lower case, `_` replaced by `-`.
std::string port_of(std::string_view find_package_name) {
    std::string port;
    std::ranges::transform(find_package_name, std::back_inserter(port), [](char character) {
        return character == '_' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    });
    return port;
}

std::expected<void, std::string> remove_packages(const Project& loaded, const PendingProject& pending,
                                                 ProjectWorkspace& workspace) {
    const auto still_linked = linked_packages(pending.project);
    for (const auto& name : linked_packages(loaded)) {
        if (still_linked.contains(name)) {
            continue;
        }
        auto& top = workspace.file(std::string{TopLevelFile});
        top.set_text(cmake::remove_find_package(top.text(), name));
        auto& manifest = workspace.file(std::string{ManifestFile});
        if (!manifest.old_text()) {
            continue;
        }
        if (auto edited = edit_manifest(manifest, vcpkg::remove_port(manifest.text(), port_of(name))); !edited) {
            return edited;
        }
    }
    return {};
}

}  // namespace

ProjectChanges project_changes(const Project& loaded, const PendingProject& pending, const ReadFile& read) {
    ProjectWorkspace workspace{read};
    rewrite_loaded_targets(loaded, pending, workspace);
    append_new_targets(loaded, pending, workspace);
    write_qt_auto(loaded, pending, workspace);
    if (auto written = write_qt_links(loaded, pending, workspace); !written) {
        return std::unexpected{written.error()};
    }
    create_sources(pending, workspace);
    if (auto added = add_packages(pending, workspace); !added) {
        return std::unexpected{added.error()};
    }
    if (auto removed = remove_packages(loaded, pending, workspace); !removed) {
        return std::unexpected{removed.error()};
    }
    auto changes = workspace.changes();
    if (auto checked = check_single_definitions(changes); !checked) {
        return std::unexpected{checked.error()};
    }
    return changes;
}

}  // namespace agentic_cmake::tool
