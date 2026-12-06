#include "tool/namespace_edit.h"

#include <QCoreApplication>
#include <QString>

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <utility>

#include "model/project.h"
#include "tool/alias_edits.h"
#include "tool/alias_name.h"

namespace agentic_cmake::tool {

namespace {

// The name of each library that joins the namespace, to its new alias.
using Renames = std::map<std::string, std::string, std::less<>>;

std::unexpected<std::string> every_library_in(std::string_view ns) {
    const auto qns = QString::fromUtf8(ns.data(), static_cast<qsizetype>(ns.size()));
    return std::unexpected{QCoreApplication::translate("NamespaceEdit", "Every library is already in the namespace %1")
                               .arg(qns)
                               .toStdString()};
}

bool is_library(TargetType type) {
    return type != TargetType::Executable && type != TargetType::Utility;
}

bool has_alias(const Project& project, const Target& target, const std::string& alias) {
    const auto mapped = project.aliases().find(alias);
    return (mapped != project.aliases().end() && mapped->second == target.name) ||
           std::ranges::contains(target.declared.aliases, alias, &SettingValue::value);
}

// True for an editable library of the project that does not have the alias yet.
bool joins_namespace(const Project& project, const Target& target, const std::string& alias) {
    return is_library(target.type) && target.editable && !target.external && !has_alias(project, target, alias);
}

// The pending project where every unlocked link to a renamed library names its alias; the targets whose links
// changed are marked changed.
PendingProject with_links_renamed(PendingProject pending, const Renames& renames) {
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        for (auto& link : target.declared.links) {
            const auto renamed = renames.find(link.value);
            if (renamed != renames.end() && link.call.lock == CallLock::None) {
                link.value = renamed->second;
                pending.changed_targets.insert(target.name);
            }
        }
    }
    pending.project = Project{pending.project.directories(), std::move(targets), pending.project.aliases(),
                              pending.project.name(), pending.project.qt_auto()};
    return pending;
}

}  // namespace

EditResult add_namespace(const PendingProject& pending, std::string_view ns) {
    if (auto checked = check_alias_segments(ns); !checked) {
        return std::unexpected{checked.error()};
    }
    auto result = pending;
    Renames renames;
    for (const auto& target : pending.project.targets()) {
        auto alias = std::string{ns} + "::" + target.name;
        if (!joins_namespace(pending.project, target, alias)) {
            continue;
        }
        auto added = add_alias(result, target.name, alias);
        if (!added) {
            return std::unexpected{added.error()};
        }
        result = std::move(*added);
        renames.emplace(target.name, std::move(alias));
    }
    if (renames.empty()) {
        return every_library_in(ns);
    }
    return with_links_renamed(std::move(result), renames);
}

}  // namespace agentic_cmake::tool
