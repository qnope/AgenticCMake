#include "tool/project_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "cmake/alias_call.h"
#include "cmake/call_extent.h"
#include "cmake/call_format.h"
#include "cmake/command_parser.h"
#include "cmake/target_rewrite.h"
#include "tool/condition_writer.h"
#include "tool/move_writes.h"
#include "tool/moved_paths.h"
#include "tool/package_writes.h"
#include "tool/project_workspace.h"
#include "tool/qt_auto_edits.h"
#include "tool/qt_link_edits.h"
#include "tool/written_targets.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view TopLevelFile = "CMakeLists.txt";

bool is_unlocked(const SettingValue& value) { return value.call.lock == CallLock::None; }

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

// True when `edited` of the pending project is the target `loaded` of the loaded project: defined on the same line of
// the same file, as written or as moved by the pending disk `moves`.
bool same_definition(const Target& loaded, const Target& edited, const std::vector<DiskMove>& moves) {
    return !loaded.external && !edited.external && loaded.definition_line > 0 &&
           loaded.definition_line == edited.definition_line &&
           (edited.definition_file == loaded.definition_file ||
            edited.definition_file == moved_path(loaded.definition_file, moves));
}

std::optional<Target> edited_target(const PendingProject& pending, const Target& loaded) {
    const auto& targets = pending.project.targets();
    const auto found = std::ranges::find_if(
        targets, [&](const Target& edited) { return same_definition(loaded, edited, pending.disk_moves); });
    return found == targets.end() ? std::nullopt : std::optional{*found};
}

bool has_loaded_target(const Project& loaded, const PendingProject& pending, const Target& edited) {
    return std::ranges::any_of(loaded.targets(), [&](const Target& target) {
        return same_definition(target, edited, pending.disk_moves);
    });
}

std::string directory_file(const Directory& directory) {
    return (std::filesystem::path{directory.source_path} / TopLevelFile).lexically_normal().generic_string();
}

// True when the pending edits moved `edited` to another folder than the one of `target` (as moved by the disk
// moves).
bool moved_to_other_folder(const Project& loaded, const Target& target, const PendingProject& pending,
                           const Target& edited) {
    const auto& old_folder = loaded.directories().at(target.directory).source_path;
    return pending.project.directories().at(edited.directory).source_path !=
           moved_path(old_folder, pending.disk_moves);
}

// The calls of `edited` written anew at the end of another file: its `add_*` call (as `loaded` was written in
// `original_text` when it is not editable), its alias calls, then the calls of target_calls.
std::vector<std::string> definition_calls(const Target& loaded, const Target& edited, std::string_view original_text) {
    // A library written with no type keyword keeps none while the user does not change its type.
    const auto untyped = edited.type == loaded.type && written_without_type(original_text, loaded.definition_line);
    auto calls = alias_calls(edited);
    calls.insert(calls.begin(), add_call_text(edited, original_text, untyped));
    std::ranges::move(target_calls(edited), std::back_inserter(calls));
    return calls;
}

// Rewrites a changed target in place in `file`, its recognized chains at their place.
void rewrite_in_place(const Target& loaded, const Target& edited, WorkingFile& file) {
    const auto original_text = file.old_text().value_or("");
    // A library written with no type keyword keeps none while the user does not change its type.
    const auto untyped = edited.type == loaded.type && written_without_type(original_text, loaded.definition_line);
    auto rewrite = target_rewrite(loaded, edited, original_text);
    auto calls = alias_calls(edited);
    calls.insert(calls.begin(), add_call_text(edited, original_text, untyped));
    rewrite.calls.insert(rewrite.calls.begin(), calls.begin(), calls.end());
    file.rewrite(rewrite.lines, rewrite.calls, rewrite.placed);
}

// Rewrites the changed targets of the loaded project in their files (as moved by the disk moves), removes the
// deleted ones, and moves the calls of a target moved to another folder to the end of the file of that folder.
void rewrite_loaded_targets(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& target : loaded.targets()) {
        if (target.external || target.definition_line <= 0) {
            continue;
        }
        const auto edited = edited_target(pending, target);
        auto& file = workspace.file(moved_path(target.definition_file, pending.disk_moves));
        if (!edited) {
            file.rewrite(target_call_lines(target), {}, {});
        } else if (moved_to_other_folder(loaded, target, pending, *edited)) {
            const auto original_text = file.old_text().value_or("");
            file.rewrite(target_call_lines(target), {}, {});
            auto& new_file = workspace.file(directory_file(pending.project.directories().at(edited->directory)));
            new_file.set_text(cmake::append_calls(new_file.text(), definition_calls(target, *edited, original_text)));
        } else if (pending.changed_targets.contains(edited->name)) {
            rewrite_in_place(target, *edited, file);
        }
    }
}

// Appends the new targets to their directory files, and each new directory to its parent file.
void append_new_targets(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    const auto& directories = pending.project.directories();
    for (const auto& target : pending.project.targets()) {
        if (target.external || !pending.changed_targets.contains(target.name) ||
            has_loaded_target(loaded, pending, target)) {
            continue;
        }
        auto calls = alias_calls(target);
        std::ranges::move(target_calls(target), std::back_inserter(calls));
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

// The changes without those of the files of the removed folders, which Apply deletes.
std::vector<FileChange> without_removed_folders(std::vector<FileChange> changes,
                                                const std::vector<std::string>& removed) {
    std::erase_if(changes, [&](const FileChange& change) {
        return std::ranges::contains(removed, std::filesystem::path{change.path}.parent_path().generic_string());
    });
    return changes;
}

// Whether `path`, relative to the source folder, names a file outside it.
bool is_outside_source(const std::string& path) {
    const auto normal = std::filesystem::path{path}.lexically_normal().generic_string();
    return std::filesystem::path{path}.has_root_path() || normal == ".." || normal.starts_with("../");
}

// Nothing, or the error that names a file of `changes` outside the source folder: the writer never writes one.
std::expected<void, std::string> check_inside_source(const std::vector<FileChange>& changes) {
    const auto outside = std::ranges::find_if(changes, is_outside_source, &FileChange::path);
    if (outside == changes.end()) {
        return {};
    }
    return std::unexpected{QCoreApplication::translate("ProjectWriter", "%1 is not part of the project and cannot be "
                                                                        "written")
                               .arg(QString::fromStdString(outside->path))
                               .toStdString()};
}

}  // namespace

ProjectChanges project_changes(const Project& loaded, const PendingProject& pending, const ReadFile& read) {
    // The files are taken at their paths once the disk moves are applied, read where they are before.
    ProjectWorkspace workspace{
        [&](const std::string& path) { return read(original_path(path, pending.disk_moves)); }};
    rewrite_loaded_targets(loaded, pending, workspace);
    rewrite_options(loaded, pending.project, workspace);
    append_new_targets(loaded, pending, workspace);
    write_directory_conditions(loaded, pending, workspace);
    add_new_options(pending.project, workspace);
    write_subdirectory_moves(loaded, pending, workspace);
    write_qt_auto(loaded, pending, workspace);
    if (auto written = write_qt_links(loaded, pending, workspace); !written) {
        return std::unexpected{written.error()};
    }
    create_sources(pending, workspace);
    if (auto written = write_packages(loaded, pending, workspace); !written) {
        return std::unexpected{written.error()};
    }
    auto changes = without_removed_folders(workspace.changes(), removed_folders(loaded, pending));
    if (auto checked = check_single_definitions(changes); !checked) {
        return std::unexpected{checked.error()};
    }
    if (auto checked = check_inside_source(changes); !checked) {
        return std::unexpected{checked.error()};
    }
    return changes;
}

}  // namespace agentic_cmake::tool
