#include "gui/target_edit_controls.h"

#include <algorithm>
#include <format>
#include <functional>
#include <set>
#include <utility>

#include <QCoreApplication>
#include <QModelIndex>

#include "model/project.h"
#include "model/target_details_model.h"
#include "tool/alias_name.h"
#include "tool/edit_commands.h"
#include "tool/precompile_reuse_edits.h"
#include "tool/project_edits.h"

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
            {PrecompileHeaders, controls_tr("Precompiled header…")},
            {PrecompileHeaders, controls_tr("Reuse precompiled headers from…"), true},
            {Aliases, controls_tr("Alias")},
            {Links, controls_tr("Links")}};
}

bool add_entry_enabled(model::SettingCategory category, const model::Target& target) {
    if (category != model::SettingCategory::Aliases) {
        return true;
    }
    return target.editable && !target.external && target.type != model::TargetType::Utility;
}

std::string proposed_alias(const model::PendingProject& pending, std::string_view target) {
    const auto& project_name = pending.project.name();
    const auto base =
        project_name.empty() ? std::format("{}_alias", target) : std::format("{}::{}", project_name, target);
    // A name that CMake does not accept is proposed as it is: adding it gives the message of the refusal.
    if (!tool::check_alias_segments(base)) {
        return base;
    }
    auto alias = base;
    for (int suffix = 2; !tool::check_alias_name(pending, alias); ++suffix) {
        alias = std::format("{}_{}", base, suffix);
    }
    return alias;
}

std::vector<LinkCandidate> link_candidates(const model::PendingProject& pending, std::string_view target) {
    std::vector<LinkCandidate> candidates;
    for (const auto& other : pending.project.targets()) {
        if (!other.external && other.name != target) {
            const auto& name = other.declared.aliases.empty() ? other.name : other.declared.aliases.front().value;
            candidates.push_back({name, LinkKind::Target, QString::fromStdString(name)});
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

std::string precompile_header_value(const model::PendingProject& pending, std::string_view target,
                                    const std::filesystem::path& chosen) {
    const auto name = chosen.filename().generic_string();
    if (name.starts_with('<') && name.ends_with('>')) {
        return name;
    }
    return chosen.has_root_directory() ? source_path(pending, target, chosen) : chosen.generic_string();
}

std::vector<std::string> reuse_choices(const model::PendingProject& pending, std::string_view target) {
    std::vector<std::string> choices;
    for (const auto& other : pending.project.targets()) {
        if (tool::set_precompile_reuse(pending, target, other.name)) {
            choices.push_back(other.name);
        }
    }
    return choices;
}

std::expected<void, std::string> push_precompile_header(tool::EditSession& session, std::string_view target,
                                                        const std::string& header) {
    const auto found = session.pending().project.find_target(target);
    const auto visibility = default_visibility(found ? found->type : model::TargetType::Executable);
    return session.push_edit(controls_tr("Add precompiled header").toStdString(),
                             [&](const model::PendingProject& pending) {
                                 return tool::add_value(pending, target, model::SettingCategory::PrecompileHeaders,
                                                        header, visibility);
                             });
}

std::expected<void, std::string> push_reuse(tool::EditSession& session, std::string_view target,
                                            std::string_view other) {
    const auto text = controls_tr("Reuse precompiled headers from %1")
                          .arg(QString::fromUtf8(other.data(), static_cast<qsizetype>(other.size())));
    return session.push_edit(text.toStdString(), [&](const model::PendingProject& pending) {
        return tool::set_precompile_reuse(pending, target, other);
    });
}

std::expected<void, std::string> push_reuse_removal(tool::EditSession& session, std::string_view target) {
    return session.push_edit(controls_tr("Remove precompiled headers reuse").toStdString(),
                             [&](const model::PendingProject& pending) {
                                 return tool::remove_precompile_reuse(pending, target);
                             });
}

bool reuse_selected(const model::TargetDetailsModel& details, const QList<QModelIndex>& selected) {
    return std::ranges::any_of(selected, [&](const QModelIndex& index) {
        if (!index.isValid()) {
            return false;
        }
        const auto& row = details.node(index);
        return row.member == &model::TargetSettings::precompile_reuse && row.lock == model::CallLock::None;
    });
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

std::expected<void, std::string> remove_selected_rows(tool::ProjectTools& tools, std::string_view target,
                                                      const model::TargetDetailsModel& details,
                                                      const QList<QModelIndex>& selected) {
    // The removal of the reuse rebuilds the rows, so the selected indexes are read before it.
    const auto reuse = reuse_selected(details, selected);
    auto values = removable_values(details, selected);
    auto* session = tools.session();
    if (reuse && session != nullptr) {
        if (auto removed = push_reuse_removal(*session, target); !removed) {
            return removed;
        }
    }
    return values.empty() ? std::expected<void, std::string>{} : tools.remove_values(target, std::move(values));
}

EditControls edit_controls(const tool::EditSession* session, std::string_view target, bool read_only,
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
