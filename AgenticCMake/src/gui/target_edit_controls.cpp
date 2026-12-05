#include "gui/target_edit_controls.h"

#include <algorithm>
#include <functional>
#include <set>
#include <utility>

#include <QCoreApplication>
#include <QModelIndex>

#include "model/edit_commands.h"
#include "model/project.h"
#include "model/target_details_model.h"

namespace agentic_cmake::gui {

namespace {

QString controls_tr(const char* text) { return QCoreApplication::translate("TargetEditControls", text); }

// An imported target as the project links it: `<namespace>::<name>`, written without variable or generator
// expression, and neither a project target nor an alias of one.
bool imported(const model::Project& project, const std::string& link) {
    if (!link.contains("::") || link.contains('$')) {
        return false;
    }
    const auto alias = project.aliases().find(link);
    const auto target = project.find_target(alias == project.aliases().end() ? link : alias->second);
    return !target || target->external;
}

std::set<std::string, std::less<>> imported_targets(const model::PendingProject& pending) {
    const auto& project = pending.project;
    std::set<std::string, std::less<>> names;
    for (const auto& target : project.targets()) {
        if (target.external && imported(project, target.name)) {
            names.insert(target.name);
        }
        for (const auto& link : target.declared.links) {
            if (imported(project, link.value)) {
                names.insert(link.value);
            }
        }
    }
    for (const auto& package : pending.packages) {
        names.insert(package.imported_target);
    }
    return names;
}

}  // namespace

std::vector<AddEntry> add_menu_entries() {
    using enum model::SettingCategory;
    return {{Sources, controls_tr("Sources…")},
            {IncludeDirectories, controls_tr("Include directories")},
            {CompileDefinitions, controls_tr("Compile definitions")},
            {CompileOptions, controls_tr("Compile options")},
            {CompileFeatures, controls_tr("Compile features")},
            {Links, controls_tr("Links")}};
}

std::vector<LinkCandidate> link_candidates(const model::PendingProject& pending, std::string_view target) {
    std::vector<LinkCandidate> candidates;
    for (const auto& other : pending.project.targets()) {
        if (!other.external && other.name != target) {
            candidates.push_back({other.name, LinkKind::Target, QString::fromStdString(other.name)});
        }
    }
    for (const auto& name : imported_targets(pending)) {
        candidates.push_back({name, LinkKind::Imported, QString::fromStdString(name)});
    }
    candidates.push_back({{}, LinkKind::VcpkgPackage, controls_tr("vcpkg package…")});
    return candidates;
}

model::Visibility default_visibility(model::TargetType type) {
    return type == model::TargetType::InterfaceLibrary ? model::Visibility::Interface : model::Visibility::Private;
}

std::filesystem::path target_folder(const model::PendingProject& pending, std::string_view target) {
    const auto found = pending.project.find_target(target);
    const auto& directories = pending.project.directories();
    if (!found || found->directory >= directories.size()) {
        return pending.source_folder;
    }
    return (pending.source_folder / directories[found->directory].source_path).lexically_normal();
}

std::string source_path(const model::PendingProject& pending, std::string_view target,
                        const std::filesystem::path& chosen) {
    return chosen.lexically_normal().lexically_relative(target_folder(pending, target)).generic_string();
}

std::vector<ValueRef> removable_values(const model::TargetDetailsModel& details, const QList<QModelIndex>& selected) {
    std::vector<ValueRef> values;
    for (const auto& index : selected) {
        if (!index.isValid()) {
            continue;
        }
        const auto& row = details.node(index);
        if (row.category && row.lock == model::CallLock::None) {
            values.push_back({*row.category, row.index});
        }
    }
    std::ranges::sort(values, std::greater{},
                      [](const ValueRef& value) { return std::pair{value.category, value.index}; });
    const auto duplicates = std::ranges::unique(values);
    values.erase(duplicates.begin(), duplicates.end());
    return values;
}

model::EditResult remove_values(const model::PendingProject& pending, std::string_view target,
                                const std::vector<ValueRef>& values) {
    model::EditResult result = pending;
    for (const auto& value : values) {
        result = result.and_then([&](const model::PendingProject& edited) {
            return model::remove_value(edited, target, value.category, value.index);
        });
    }
    return result;
}

EditControls edit_controls(const model::EditSession* session, std::string_view target, bool read_only,
                           bool removable_selection) {
    if (session == nullptr || read_only) {
        return {};
    }
    const auto pending = session->has_pending_edits();
    const auto found = session->pending().project.find_target(target);
    if (!found || found->external) {
        return {.apply = pending, .cancel = pending};
    }
    return {.name = found->editable,
            .type = found->editable,
            .add = true,
            .remove = removable_selection,
            .apply = pending,
            .cancel = pending};
}

}  // namespace agentic_cmake::gui
