#include "tool/alias_edits.h"

#include <QCoreApplication>
#include <QString>

#include <algorithm>
#include <utility>
#include <vector>

#include "model/project.h"
#include "tool/alias_name.h"

namespace agentic_cmake::tool {

namespace {

using Check = std::expected<void, std::string>;

// Every message is translated in the context "AliasEdits"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "AliasEdits";

std::unexpected<std::string> refused(const char* text, std::string_view argument = {}) {
    const auto qargument = QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size()));
    auto message = QCoreApplication::translate(Context, text);
    return std::unexpected{(argument.empty() ? message : message.arg(qargument)).toStdString()};
}

bool is_locked(const SettingValue& value) { return value.call.lock != CallLock::None; }

// The target, when it may have aliases: part of the project, editable, and not a utility.
std::expected<Target, std::string> aliased_target(const PendingProject& pending, std::string_view name) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("AliasEdits", "There is no target %1"), name);
    }
    if (target->external || !target->editable || target->type == TargetType::Utility) {
        return refused(QT_TRANSLATE_NOOP("AliasEdits",
                                         "%1 is not a library or an executable defined by a plain add_library or "
                                         "add_executable call: it cannot have an alias"),
                       name);
    }
    return *target;
}

// The unlocked alias at `index` of the target, that no locked link names.
std::expected<std::string, std::string> editable_alias(const PendingProject& pending, const Target& target,
                                                       std::size_t index) {
    const auto& aliases = target.declared.aliases;
    if (index >= aliases.size()) {
        return refused(QT_TRANSLATE_NOOP("AliasEdits", "%1 has no such alias"), target.name);
    }
    const auto& alias = aliases[index];
    if (is_locked(alias)) {
        return refused(QT_TRANSLATE_NOOP("AliasEdits", "The alias %1 is locked: it is kept as written"), alias.value);
    }
    const auto locked_link = [&](const SettingValue& link) { return link.value == alias.value && is_locked(link); };
    const auto links_locked = [&](const Target& other) {
        return std::ranges::any_of(other.declared.links, locked_link);
    };
    if (std::ranges::any_of(pending.project.targets(), links_locked)) {
        return refused(QT_TRANSLATE_NOOP("AliasEdits", "A link to %1 is locked: it is kept as written"), alias.value);
    }
    return alias.value;
}

// The pending project with `target` in place of the target of the same name, these aliases, and every unlocked
// link to `old_name` renamed `new_name`; the targets whose aliases or links changed are marked changed.
PendingProject with_aliases(const PendingProject& pending, const Target& target, Project::Aliases aliases,
                            std::string_view old_name, const std::string& new_name) {
    auto result = pending;
    auto targets = pending.project.targets();
    for (auto& changed : targets) {
        if (changed.name == target.name) {
            changed = target;
        }
        for (auto& link : changed.declared.links) {
            if (!old_name.empty() && link.value == old_name && !is_locked(link)) {
                link.value = new_name;
                result.changed_targets.insert(changed.name);
            }
        }
    }
    result.changed_targets.insert(target.name);
    result.project = Project{pending.project.directories(), std::move(targets), std::move(aliases),
                             pending.project.name(), pending.project.qt_auto()};
    return result;
}

}  // namespace

EditResult add_alias(const PendingProject& pending, std::string_view name, std::string alias) {
    auto target = aliased_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    if (auto checked = check_alias_name(pending, alias); !checked) {
        return std::unexpected{checked.error()};
    }
    auto aliases = pending.project.aliases();
    aliases.insert_or_assign(alias, target->name);
    target->declared.aliases.push_back({.value = std::move(alias)});
    return with_aliases(pending, *target, std::move(aliases), {}, {});
}

EditResult rename_alias(const PendingProject& pending, std::string_view name, std::size_t index,
                        std::string alias) {
    auto target = aliased_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    const auto old_name = editable_alias(pending, *target, index);
    if (!old_name) {
        return std::unexpected{old_name.error()};
    }
    if (auto checked = check_alias_name(pending, alias); !checked) {
        return std::unexpected{checked.error()};
    }
    auto aliases = pending.project.aliases();
    aliases.erase(*old_name);
    aliases.insert_or_assign(alias, target->name);
    target->declared.aliases[index].value = alias;
    return with_aliases(pending, *target, std::move(aliases), *old_name, alias);
}

EditResult remove_alias(const PendingProject& pending, std::string_view name, std::size_t index) {
    auto target = aliased_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    const auto old_name = editable_alias(pending, *target, index);
    if (!old_name) {
        return std::unexpected{old_name.error()};
    }
    auto aliases = pending.project.aliases();
    aliases.erase(*old_name);
    auto& declared = target->declared.aliases;
    declared.erase(declared.begin() + static_cast<std::ptrdiff_t>(index));
    return with_aliases(pending, *target, std::move(aliases), *old_name, target->name);
}

EditResult change_alias_visibility() {
    return refused(QT_TRANSLATE_NOOP("AliasEdits", "An alias has no visibility"));
}

}  // namespace agentic_cmake::tool
