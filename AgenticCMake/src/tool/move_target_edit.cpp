#include "tool/move_target_edit.h"

#include <QCoreApplication>

#include <algorithm>
#include <expected>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "model/disk_moves.h"
#include "model/project.h"
#include "tool/pending_folder_reader.h"
#include "tool/project_paths.h"
#include "tool/relocated_path.h"

namespace agentic_cmake::tool {

namespace {

using model::DiskMove;
using model::MoveKind;
using Check = std::expected<void, std::string>;
using Paths = std::set<std::string, std::less<>>;

// A refusal whose message, translated in the context "MoveTargetEdit", has a %1 (and a %2) replaced by the arguments.
std::unexpected<std::string> refused(const char* text, std::string_view first, std::string_view second = {}) {
    const auto to_qstring = [](std::string_view part) {
        return QString::fromUtf8(part.data(), static_cast<qsizetype>(part.size()));
    };
    auto message = QCoreApplication::translate("MoveTargetEdit", text).arg(to_qstring(first));
    if (!second.empty()) {
        message = message.arg(to_qstring(second));
    }
    return std::unexpected{message.toStdString()};
}

std::string target_folder(const Project& project, const Target& target) {
    return folder_key(project.directories()[target.directory].source_path);
}

bool is_locked(const SettingValue& value) { return value.call.lock != CallLock::None; }

std::vector<const std::vector<SettingValue>*> all_values(const TargetSettings& settings) {
    return {&settings.sources,         &settings.include_directories, &settings.compile_definitions,
            &settings.compile_options, &settings.compile_features,    &settings.links,
            &settings.aliases,         &settings.resources};
}

Check check_movable(const Target& target) {
    if (target.external || target.conditional || !target.editable) {
        return refused(QT_TRANSLATE_NOOP("MoveTargetEdit",
                                         "%1 is not defined by a plain add_executable or add_library call outside "
                                         "any condition: it cannot be moved"),
                       target.name);
    }
    for (const auto* values : all_values(target.declared)) {
        if (const auto value = std::ranges::find_if(*values, is_locked); value != values->end()) {
            return refused(QT_TRANSLATE_NOOP("MoveTargetEdit",
                                             "The value %1 of %2 is locked: the call that holds it is kept as "
                                             "written, so %2 cannot be moved"),
                           value->value, target.name);
        }
    }
    return {};
}

// What the folders of the project and the other targets hold, as seen from the moved target.
struct Surroundings {
    std::vector<std::string> project_folders{};
    Paths other_paths{};  // the sources and include directories of the other targets
};

Surroundings surroundings(const Project& project, std::string_view moved) {
    Surroundings result;
    for (const auto& directory : project.directories()) {
        result.project_folders.push_back(folder_key(directory.source_path));
    }
    for (const auto& target : project.targets()) {
        const auto folder = target_folder(project, target);
        if (target.name == moved || target.external) {
            continue;
        }
        for (const auto* values : {&target.declared.sources, &target.declared.resources,
                                   &target.declared.include_directories}) {
            std::ranges::copy(listed_paths(*values, folder), std::inserter(result.other_paths, result.other_paths.end()));
        }
    }
    return result;
}

// True when `path` is strictly inside `old_folder` and in none of its project subfolders, which do not move.
bool moves_with_folder(std::string_view path, std::string_view old_folder, const Surroundings& around) {
    const auto rest = path_under(path, old_folder);
    return rest && !rest->empty() && std::ranges::none_of(around.project_folders, [&](const std::string& folder) {
        return folder != old_folder && path_under(folder, old_folder) && path_under(path, folder);
    });
}

// The parent folder and the name of a path.
std::pair<std::string, std::string> split_path(std::string_view path) {
    const auto slash = path.rfind('/');
    return slash == std::string_view::npos
               ? std::pair{std::string{}, std::string{path}}
               : std::pair{std::string{path.substr(0, slash)}, std::string{path.substr(slash + 1)}};
}

bool exists_on_disk(std::string_view path, const FolderReader& read_folder) {
    const auto [parent, name] = split_path(path);
    return std::ranges::contains(read_folder(parent).entries, name);
}

// The moves of the files and folders of the moved target, and of the files it lists that the pending edits create.
struct MovePlan {
    std::vector<DiskMove> moves{};
    std::vector<PathMove> created_files{};
};

// The include directories of the target that move as whole folders: inside the old folder, on disk, and holding
// nothing that another target uses and no project folder.
std::vector<std::string> moved_include_folders(const Target& target, std::string_view old_folder,
                                               const Surroundings& around, const FolderReader& read_folder) {
    std::vector<std::string> folders;
    for (const auto& path : listed_paths(target.declared.include_directories, old_folder)) {
        const auto holds = [&](const std::string& other) { return path_under(other, path).has_value(); };
        if (moves_with_folder(path, old_folder, around) && std::ranges::none_of(around.other_paths, holds) &&
            std::ranges::none_of(around.project_folders, holds) && exists_on_disk(path, read_folder)) {
            folders.push_back(path);
        }
    }
    return folders;
}

MovePlan plan_moves(const PendingProject& pending, const Target& target, const Relocation& relocation,
                    const Surroundings& around, const FolderReader& read_folder) {
    const auto& old_folder = relocation.old_folder;
    const auto new_place = [&](const std::string& path) {
        return child_path(relocation.new_folder, *path_under(path, old_folder));
    };
    MovePlan plan;
    const auto folders = moved_include_folders(target, old_folder, around, read_folder);
    for (const auto& folder : folders) {
        plan.moves.push_back(DiskMove{MoveKind::Folder, folder, new_place(folder)});
    }
    for (const auto& path : listed_paths(target.declared.sources, old_folder)) {
        const auto in_moved_folder = std::ranges::any_of(
            folders, [&](const std::string& folder) { return path_under(path, folder).has_value(); });
        if (in_moved_folder || !moves_with_folder(path, old_folder, around) || around.other_paths.contains(path)) {
            continue;
        }
        if (std::ranges::contains(pending.sources_to_create, path)) {
            plan.created_files.push_back(PathMove{path, new_place(path)});
        } else {
            plan.moves.push_back(DiskMove{MoveKind::File, path, new_place(path)});
        }
    }
    return plan;
}

Check check_free(std::string_view path, const Surroundings& around, const FolderReader& read_folder) {
    const auto at_path = [&](const std::string& other) { return path_under(other, path).has_value(); };
    if (exists_on_disk(path, read_folder) || std::ranges::any_of(around.other_paths, at_path) ||
        std::ranges::any_of(around.project_folders, at_path)) {
        return refused(QT_TRANSLATE_NOOP("MoveTargetEdit", "The file %1 already exists"), path);
    }
    return {};
}

Check check_plan(const MovePlan& plan, const Surroundings& around, const FolderReader& read_folder) {
    for (const auto& move : plan.moves) {
        if (auto checked = check_free(move.to, around, read_folder); !checked) {
            return checked;
        }
    }
    for (const auto& move : plan.created_files) {
        if (auto checked = check_free(move.to, around, read_folder); !checked) {
            return checked;
        }
    }
    return {};
}

// The files of the old folder (outside its project subfolders) that its targets list.
std::vector<std::string> folder_files(const Project& project, const Directory& old_directory,
                                      const Surroundings& around) {
    const auto old_folder = folder_key(old_directory.source_path);
    std::vector<std::string> files;
    for (const auto& name : old_directory.targets) {
        const auto target = project.find_target(name);
        for (auto& path : listed_paths(target ? target->declared.sources : std::vector<SettingValue>{}, old_folder)) {
            if (moves_with_folder(path, old_folder, around)) {
                files.push_back(std::move(path));
            }
        }
    }
    return files;
}

void relocate(std::vector<SettingValue>& values, const Relocation& relocation) {
    for (auto& value : values) {
        value.value = relocated_path(value.value, relocation);
    }
}

// The pending project where the target is in the folder at `new_index`, with its path values relocated.
PendingProject with_target_moved(const PendingProject& pending, std::string_view name, std::size_t new_index,
                                 const Relocation& relocation) {
    auto directories = pending.project.directories();
    auto targets = pending.project.targets();
    const auto target = std::ranges::find(targets, name, &Target::name);
    std::erase(directories[target->directory].targets, name);
    directories[new_index].targets.emplace_back(name);
    target->directory = new_index;
    relocate(target->declared.sources, relocation);
    relocate(target->declared.include_directories, relocation);
    auto result = pending;
    result.project = Project{std::move(directories), std::move(targets), pending.project.aliases(),
                             pending.project.name(), pending.project.qt_auto()};
    result.changed_targets.emplace(name);
    return result;
}

PendingProject with_plan(PendingProject pending, const MovePlan& plan) {
    for (const auto& move : plan.moves) {
        pending.disk_moves = model::with_disk_move(std::move(pending.disk_moves), move);
    }
    for (const auto& move : plan.created_files) {
        std::ranges::replace(pending.sources_to_create, move.from, move.to);
    }
    return pending;
}

std::expected<std::size_t, std::string> folder_index(const Project& project, std::string_view folder) {
    const auto& directories = project.directories();
    const auto found = std::ranges::find(directories, folder, &Directory::source_path);
    if (found == directories.end() || found->external) {
        return refused(QT_TRANSLATE_NOOP("MoveTargetEdit", "There is no folder %1 in the project"), folder);
    }
    return static_cast<std::size_t>(found - directories.begin());
}

}  // namespace

EditResult move_target(const PendingProject& pending, std::string_view name, std::string_view folder,
                       const FolderReader& read_folder) {
    const auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("MoveTargetEdit", "There is no target %1"), name);
    }
    if (auto checked = check_movable(*target); !checked) {
        return std::unexpected{checked.error()};
    }
    const auto new_index = folder_index(pending.project, folder);
    if (!new_index) {
        return std::unexpected{new_index.error()};
    }
    if (*new_index == target->directory) {
        return pending;
    }
    const auto& directories = pending.project.directories();
    const auto& old_directory = directories[target->directory];
    const auto around = surroundings(pending.project, name);
    Relocation relocation{.old_folder = folder_key(old_directory.source_path),
                          .new_folder = folder_key(directories[*new_index].source_path),
                          .folder_files = folder_files(pending.project, old_directory, around)};
    // What exists on disk once the pending edits are applied.
    const auto read_pending_folder = pending_folder_reader(pending, read_folder);
    const auto plan = plan_moves(pending, *target, relocation, around, read_pending_folder);
    if (auto checked = check_plan(plan, around, read_pending_folder); !checked) {
        return std::unexpected{checked.error()};
    }
    for (const auto& move : plan.moves) {
        auto& moves = move.kind == MoveKind::File ? relocation.file_moves : relocation.folder_moves;
        moves.push_back(PathMove{move.from, move.to});
    }
    relocation.file_moves.insert(relocation.file_moves.end(), plan.created_files.begin(), plan.created_files.end());
    const auto moved = with_plan(with_target_moved(pending, name, *new_index, relocation), plan);
    return without_empty_folder(moved, old_directory.source_path, pending_folder_reader(moved, read_folder));
}

}  // namespace agentic_cmake::tool
