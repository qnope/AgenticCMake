#include "tool/target_structure_edits.h"

#include <QCoreApplication>

#include <algorithm>
#include <filesystem>
#include <utility>
#include <vector>

#include "tool/precompile_reuse_cleanup.h"

namespace agentic_cmake::tool {

namespace {

using Check = std::expected<void, std::string>;

// Every message is translated in the context "TargetStructureEdits"; its literals are marked with
// QT_TRANSLATE_NOOP.
constexpr auto Context = "TargetStructureEdits";

std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate(Context, text).toStdString()};
}

QString to_qstring(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

// A refusal whose message has a %1, replaced by `argument`.
std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    return std::unexpected{QCoreApplication::translate(Context, text).arg(to_qstring(argument)).toStdString()};
}

// A refusal whose message has a %1 and a %2, replaced by `first` and `second`.
std::unexpected<std::string> refused(const char* text, std::string_view first, std::string_view second) {
    return std::unexpected{
        QCoreApplication::translate(Context, text).arg(to_qstring(first), to_qstring(second)).toStdString()};
}

bool is_name_character(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || std::string_view{"_.+-"}.contains(character);
}

Check check_name(const PendingProject& pending, std::string_view name) {
    if (name.empty()) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "The name of a target cannot be empty"));
    }
    if (!std::ranges::all_of(name, is_name_character)) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                         "The name %1 may only have the characters A-Z a-z 0-9 _ . + -"),
                       name);
    }
    if (pending.project.find_target(name)) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "A target is already named %1"), name);
    }
    return {};
}

// The target, when its name and type may be edited.
std::expected<Target, std::string> structure_target(const PendingProject& pending, std::string_view name) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "There is no target %1"), name);
    }
    if (target->external || !target->editable) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                         "%1 is not defined by a plain add_executable or add_library call"),
                       name);
    }
    return *target;
}

bool is_locked(const SettingValue& value) { return value.call.lock != CallLock::None; }

Check check_no_locked_link(const PendingProject& pending, std::string_view name) {
    for (const auto& target : pending.project.targets()) {
        if (std::ranges::any_of(target.declared.links,
                                [&](const SettingValue& link) { return link.value == name && is_locked(link); })) {
            return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "A link to %1 is locked: it is kept as written"),
                           name);
        }
    }
    return {};
}

// A locked call of the target names it as written: renaming or deleting the target would leave that call on a
// target that no longer exists.
Check check_no_locked_value(const Target& target) {
    const auto& settings = target.declared;
    for (const auto* values : {&settings.sources, &settings.include_directories, &settings.compile_definitions,
                               &settings.compile_options, &settings.compile_features, &settings.links,
                               &settings.precompile_headers, &settings.precompile_reuse}) {
        if (const auto value = std::ranges::find_if(*values, is_locked); value != values->end()) {
            return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                             "The value %1 of %2 is locked: the call that holds it is kept as "
                                             "written, so %2 cannot be renamed or deleted"),
                           value->value, target.name);
        }
    }
    return {};
}

// A locked alias call names the target as written: renaming or deleting the target would leave it aliasing a
// target that no longer exists.
Check check_no_locked_alias(const Target& target) {
    if (const auto alias = std::ranges::find_if(target.declared.aliases, is_locked);
        alias != target.declared.aliases.end()) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                         "The alias %1 of %2 is locked: its call is kept as written, so %2 cannot "
                                         "be renamed or deleted"),
                       alias->value, target.name);
    }
    return {};
}

// The checks that the target of this name may be renamed or deleted.
Check check_unlocked(const PendingProject& pending, const Target& target) {
    for (const auto& checked : {check_no_locked_value(target), check_no_locked_alias(target),
                                check_no_locked_reuse(pending, target.name)}) {
        if (!checked) {
            return checked;
        }
    }
    return check_no_locked_link(pending, target.name);
}

// The checks that no locked link names an alias of the target, which deleting it removes.
Check check_no_locked_alias_link(const PendingProject& pending, const Target& target) {
    for (const auto& alias : target.declared.aliases) {
        if (auto checked = check_no_locked_link(pending, alias.value); !checked) {
            return checked;
        }
    }
    return {};
}

// `project` with these directories, targets and aliases; its name, Qt switches and options are kept.
Project rebuilt(const Project& project, std::vector<Directory> directories, std::vector<Target> targets,
                Project::Aliases aliases) {
    return project.with_targets(std::move(directories), std::move(targets)).with_aliases(std::move(aliases));
}

// The pending project where every dependency on `name` is renamed to `replacement`, or removed when there is
// none, and every alias of `name` aliases `replacement`, or is removed when there is none.
PendingProject retargeted(PendingProject pending, std::string_view name,
                          const std::optional<std::string>& replacement) {
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        if (replacement) {
            std::ranges::replace(target.dependencies, name, *replacement);
        } else {
            std::erase(target.dependencies, name);
        }
    }
    auto aliases = pending.project.aliases();
    if (replacement) {
        std::ranges::for_each(aliases, [&](auto& alias) {
            if (alias.second == name) {
                alias.second = *replacement;
            }
        });
    } else {
        std::erase_if(aliases, [&](const auto& alias) { return alias.second == name; });
    }
    pending.project = rebuilt(pending.project, pending.project.directories(), std::move(targets), std::move(aliases));
    return pending;
}

// The pending project with every unlocked link to `name` renamed to `replacement`, or removed when there is
// none; the targets whose links changed are marked changed. The dependencies are left to retargeted.
PendingProject relinked(PendingProject pending, std::string_view name, const std::optional<std::string>& replacement) {
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        const auto links_to_name = [&](const SettingValue& link) { return link.value == name && !is_locked(link); };
        if (!std::ranges::any_of(target.declared.links, links_to_name)) {
            continue;
        }
        if (replacement) {
            std::ranges::for_each(target.declared.links, [&](SettingValue& link) {
                if (links_to_name(link)) {
                    link.value = *replacement;
                }
            });
        } else {
            std::erase_if(target.declared.links, links_to_name);
        }
        pending.changed_targets.insert(target.name);
    }
    pending.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    return pending;
}

// The pending project where `edit` changed the target of this name and the list of targets of its directory.
template <class Edit>
PendingProject with_edited_target(const PendingProject& pending, std::string_view name, Edit edit) {
    auto result = pending;
    auto directories = pending.project.directories();
    auto targets = pending.project.targets();
    const auto target = std::ranges::find(targets, name, &Target::name);
    edit(targets, target, directories[target->directory].targets);
    result.project = pending.project.with_targets(std::move(directories), std::move(targets));
    return result;
}

// The values of an interface library: PUBLIC and no-keyword values become INTERFACE, PRIVATE values are removed,
// and so is the reuse of precompiled headers, which an interface library cannot have.
std::expected<TargetSettings, std::string> interface_settings(TargetSettings settings) {
    if (const auto reuse = std::ranges::find_if(settings.precompile_reuse, is_locked);
        reuse != settings.precompile_reuse.end()) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                         "The reuse of the precompiled headers of %1 is locked: it cannot be removed"),
                       reuse->value);
    }
    settings.precompile_reuse.clear();
    for (auto* values : {&settings.sources, &settings.include_directories, &settings.compile_definitions,
                         &settings.compile_options, &settings.compile_features, &settings.links,
                         &settings.precompile_headers}) {
        for (const auto& value : *values) {
            if (value.visibility != Visibility::Interface && is_locked(value)) {
                return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                                 "The value %1 is locked: it cannot become INTERFACE"),
                               value.value);
            }
        }
        std::erase_if(*values, [](const SettingValue& value) { return value.visibility == Visibility::Private; });
        for (auto& value : *values) {
            value.visibility = Visibility::Interface;
        }
    }
    return settings;
}

std::string subdirectory_path(const Directory& directory, std::string_view subdirectory) {
    return (std::filesystem::path{directory.source_path} / subdirectory).lexically_normal().generic_string();
}

Check check_subdirectory(const PendingProject& pending, const Directory& directory, std::string_view subdirectory) {
    if (subdirectory.empty() || subdirectory.contains('/') || subdirectory.contains('\\')) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits",
                                         "The name of the subdirectory cannot be empty or have / or \\"));
    }
    const auto path = subdirectory_path(directory, subdirectory);
    if (std::ranges::contains(pending.project.directories(), path, &Directory::source_path) ||
        std::filesystem::exists(pending.source_folder / path)) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "The directory %1 already exists"), path);
    }
    return {};
}

Check check_request(const PendingProject& pending, const NewTarget& request) {
    if (auto checked = check_name(pending, request.name); !checked) {
        return checked;
    }
    const auto& directories = pending.project.directories();
    if (request.directory >= directories.size() || directories[request.directory].external) {
        return refused(QT_TRANSLATE_NOOP("TargetStructureEdits", "%1 cannot be created outside the project"),
                       request.name);
    }
    if (request.subdirectory) {
        return check_subdirectory(pending, directories[request.directory], *request.subdirectory);
    }
    return {};
}

}  // namespace

EditResult rename_target(const PendingProject& pending, std::string_view name, const std::string& new_name) {
    auto target = structure_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    for (const auto& checked : {check_name(pending, new_name), check_unlocked(pending, *target)}) {
        if (!checked) {
            return std::unexpected{checked.error()};
        }
    }
    auto result = with_edited_target(pending, name, [&](auto&, auto renamed, auto& directory_targets) {
        renamed->name = new_name;
        std::ranges::replace(directory_targets, name, new_name);
    });
    result = retargeted(relinked(std::move(result), name, new_name), name, new_name);
    result = with_renamed_reuses(std::move(result), name, new_name);
    result.changed_targets.erase(std::string{name});
    result.changed_targets.insert(new_name);
    return result;
}

EditResult change_type(const PendingProject& pending, std::string_view name, TargetType type) {
    auto target = structure_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    if (type == TargetType::InterfaceLibrary && target->type != TargetType::InterfaceLibrary) {
        auto settings = interface_settings(target->declared);
        if (!settings) {
            return std::unexpected{settings.error()};
        }
        target->declared = *std::move(settings);
    }
    const bool to_interface = type == TargetType::InterfaceLibrary && target->type != TargetType::InterfaceLibrary;
    target->type = type;
    auto result = with_edited_target(pending, name, [&](auto&, auto retyped, auto&) { *retyped = *target; });
    result.changed_targets.insert(std::string{name});
    return to_interface ? without_reuses_of(std::move(result), name) : result;
}

EditResult create_target(const PendingProject& pending, const NewTarget& request) {
    if (auto checked = check_request(pending, request); !checked) {
        return std::unexpected{checked.error()};
    }
    auto directories = pending.project.directories();
    auto index = request.directory;
    if (request.subdirectory) {
        index = directories.size();
        directories[request.directory].subdirectories.push_back(index);
        directories.push_back(Directory{.source_path = subdirectory_path(directories[request.directory],
                                                                          *request.subdirectory),
                                        .parent = request.directory});
    }
    directories[index].targets.push_back(request.name);
    auto targets = pending.project.targets();
    targets.push_back(Target{
        .name = request.name,
        .type = request.type,
        .directory = index,
        .definition_file = subdirectory_path(directories[index], "CMakeLists.txt"),
        .editable = true,
    });
    auto result = pending;
    result.project = pending.project.with_targets(std::move(directories), std::move(targets));
    result.changed_targets.insert(request.name);
    if (request.type == TargetType::InterfaceLibrary) {
        return result;
    }
    return add_source(result, request.name, request.name + ".cpp");
}

EditResult delete_target(const PendingProject& pending, std::string_view name) {
    auto target = structure_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    for (const auto& checked : {check_unlocked(pending, *target), check_no_locked_alias_link(pending, *target)}) {
        if (!checked) {
            return std::unexpected{checked.error()};
        }
    }
    auto result = with_edited_target(pending, name, [&](auto& targets, auto deleted, auto& directory_targets) {
        std::erase(directory_targets, name);
        targets.erase(deleted);
    });
    for (const auto& alias : target->declared.aliases) {
        result = relinked(std::move(result), alias.value, std::nullopt);
    }
    result = retargeted(relinked(std::move(result), name, std::nullopt), name, std::nullopt);
    result = without_reuses_of(std::move(result), name);
    result.changed_targets.erase(std::string{name});
    return result;
}

}  // namespace agentic_cmake::tool
