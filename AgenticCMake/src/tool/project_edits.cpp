#include "tool/project_edits.h"

#include <QCoreApplication>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <utility>
#include <variant>

#include "tool/alias_edits.h"
#include "tool/precompile_reuse_cleanup.h"
#include "tool/qt_auto_edits.h"

namespace agentic_cmake::tool {

namespace {

// Every message is translated in the context "ProjectEdits"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "ProjectEdits";

std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    return std::unexpected{QCoreApplication::translate(Context, text)
                               .arg(QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size())))
                               .toStdString()};
}

std::vector<SettingValue>& values_of(TargetSettings& settings, SettingCategory category) {
    switch (category) {
    case SettingCategory::Sources:
        return settings.sources;
    case SettingCategory::IncludeDirectories:
        return settings.include_directories;
    case SettingCategory::CompileDefinitions:
        return settings.compile_definitions;
    case SettingCategory::CompileOptions:
        return settings.compile_options;
    case SettingCategory::CompileFeatures:
        return settings.compile_features;
    case SettingCategory::Links:
        return settings.links;
    case SettingCategory::Aliases:
        return settings.aliases;
    case SettingCategory::PrecompileHeaders:
        return settings.precompile_headers;
    }
    std::unreachable();
}

std::expected<Target, std::string> editable_target(const PendingProject& pending, std::string_view name) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "There is no target %1"), name);
    }
    if (target->external) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "%1 is not part of the project and cannot be edited"),
                       name);
    }
    return *target;
}

std::expected<void, std::string> check_visibility(const Target& target, Visibility visibility) {
    if (target.type == TargetType::InterfaceLibrary && visibility != Visibility::Interface) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "The values of the interface library %1 must be INTERFACE"),
                       target.name);
    }
    return {};
}

// Refuses a precompiled header on a target that reuses the precompiled headers of another.
std::expected<void, std::string> check_no_reuse(const Target& target, SettingCategory category) {
    if (category != SettingCategory::PrecompileHeaders || target.declared.precompile_reuse.empty()) {
        return {};
    }
    constexpr auto Text =
        QT_TRANSLATE_NOOP("ProjectEdits", "%1 reuses the precompiled headers of %2: remove the reuse first");
    return std::unexpected{
        QCoreApplication::translate(Context, Text)
            .arg(QString::fromStdString(target.name),
                 QString::fromStdString(target.declared.precompile_reuse.front().value))
            .toStdString()};
}

// The pending project with `target` in place of the target of the same name, marked changed.
PendingProject with_target(const PendingProject& pending, Target target) {
    auto result = pending;
    auto targets = pending.project.targets();
    std::ranges::replace_if(targets, [&](const Target& old) { return old.name == target.name; }, target);
    result.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    result.changed_targets.insert(target.name);
    return result;
}

// Applies `edit` to the unlocked value at `index` of a category of a target.
template <class Edit>
EditResult edit_value(const PendingProject& pending, std::string_view name, SettingCategory category,
                      std::size_t index, Edit edit) {
    auto target = editable_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    auto& values = values_of(target->declared, category);
    if (index >= values.size()) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "%1 has no such value"), name);
    }
    if (values[index].call.lock != CallLock::None) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "The value %1 is locked: it is kept as written"),
                       values[index].value);
    }
    if (auto checked = edit(*target, values, index); !checked) {
        return std::unexpected{checked.error()};
    }
    return with_target(pending, *std::move(target));
}

// True when the target has not the value with this visibility yet, so that adding it changes the target.
bool adds_value(const PendingProject& pending, std::string_view name, SettingCategory category,
                const std::string& value, Visibility visibility) {
    auto target = pending.project.find_target(name);
    return target && !std::ranges::contains(values_of(target->declared, category),
                                            SettingValue{.value = value, .visibility = visibility});
}

// The path of the source `path` of `target`, relative to the source folder of the project, or nothing when
// the source is outside that folder.
std::optional<std::filesystem::path> path_in_project(const PendingProject& pending, const Target& target,
                                                     const std::string& path) {
    const std::filesystem::path source{path};
    const auto relative =
        source.is_absolute()
            ? source.lexically_normal().lexically_relative(pending.source_folder.lexically_normal())
            : (std::filesystem::path{pending.project.directories().at(target.directory).source_path} / source)
                  .lexically_normal();
    if (relative.empty() || relative == "." || *relative.begin() == "..") {
        return std::nullopt;
    }
    return relative;
}

}  // namespace

EditResult add_value(const PendingProject& pending, std::string_view name, SettingCategory category,
                     std::string value, Visibility visibility) {
    if (category == SettingCategory::Aliases) {
        return add_alias(pending, name, std::move(value));
    }
    auto target = editable_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    if (auto checked = check_visibility(*target, visibility); !checked) {
        return std::unexpected{checked.error()};
    }
    if (auto checked = check_no_reuse(*target, category); !checked) {
        return std::unexpected{checked.error()};
    }
    if (!adds_value(pending, name, category, value, visibility)) {
        return pending;
    }
    values_of(target->declared, category).push_back({.value = std::move(value), .visibility = visibility});
    return with_target(pending, *std::move(target));
}

EditResult remove_value(const PendingProject& pending, std::string_view name, SettingCategory category,
                        std::size_t index) {
    if (category == SettingCategory::Aliases) {
        return remove_alias(pending, name, index);
    }
    auto result = edit_value(pending, name, category, index,
                             [](const Target&, std::vector<SettingValue>& values, std::size_t at) {
                                 values.erase(values.begin() + static_cast<std::ptrdiff_t>(at));
                                 return std::expected<void, std::string>{};
                             });
    if (result && category == SettingCategory::PrecompileHeaders &&
        result->project.find_target(name)->declared.precompile_headers.empty()) {
        return without_reuses_of(*std::move(result), name);
    }
    return result;
}

EditResult change_value(const PendingProject& pending, std::string_view name, SettingCategory category,
                        std::size_t index, std::string value) {
    if (category == SettingCategory::Aliases) {
        return rename_alias(pending, name, index, std::move(value));
    }
    return edit_value(pending, name, category, index,
                      [&](const Target&, std::vector<SettingValue>& values, std::size_t at) {
                          values[at].value = std::move(value);
                          return std::expected<void, std::string>{};
                      });
}

EditResult change_visibility(const PendingProject& pending, std::string_view name, SettingCategory category,
                             std::size_t index, Visibility visibility) {
    if (category == SettingCategory::Aliases) {
        return change_alias_visibility();
    }
    return edit_value(pending, name, category, index,
                      [&](const Target& target, std::vector<SettingValue>& values, std::size_t at) {
                          values[at].visibility = visibility;
                          return check_visibility(target, visibility);
                      });
}

EditResult add_source(const PendingProject& pending, std::string_view name, const std::string& path) {
    auto target = editable_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    const auto in_project = path_in_project(pending, *target, path);
    if (!in_project) {
        return refused(QT_TRANSLATE_NOOP("ProjectEdits", "The source %1 is outside the source folder of the project"),
                       path);
    }
    auto result = add_value(pending, name, SettingCategory::Sources, path, Visibility::Private);
    if (!result || !adds_value(pending, name, SettingCategory::Sources, path, Visibility::Private)) {
        return result;
    }
    if (!std::filesystem::exists(pending.source_folder / *in_project)) {
        auto to_create = in_project->generic_string();
        if (!std::ranges::contains(result->sources_to_create, to_create)) {
            result->sources_to_create.push_back(std::move(to_create));
        }
    }
    return turn_on_auto_for_source(*result, name, path);
}

EditResult link_package(const PendingProject& pending, std::string_view name, const LinkedPackage& package,
                        Visibility visibility) {
    auto result = add_value(pending, name, SettingCategory::Links, package.imported_target, visibility);
    if (result && adds_value(pending, name, SettingCategory::Links, package.imported_target, visibility) &&
        !std::ranges::contains(result->packages, package.port, &LinkedPackage::port)) {
        result->packages.push_back(package);
    }
    return result;
}

EditResult apply_value_edit(const PendingProject& pending, const ValueEdit& edit) {
    if (const auto* visibility = std::get_if<Visibility>(&edit.change)) {
        return change_visibility(pending, edit.target, edit.category, edit.index, *visibility);
    }
    return change_value(pending, edit.target, edit.category, edit.index, std::get<std::string>(edit.change));
}

}  // namespace agentic_cmake::tool
