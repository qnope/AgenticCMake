#include "tool/precompile_reuse_cleanup.h"

#include <QCoreApplication>

#include <algorithm>
#include <iterator>
#include <ranges>
#include <utility>
#include <vector>

namespace agentic_cmake::tool {

namespace {

// Every message is translated in the context "PrecompileReuseCleanup"; its literals are marked with
// QT_TRANSLATE_NOOP.
constexpr auto Context = "PrecompileReuseCleanup";

std::string message(const char* text, std::string_view first, std::string_view second) {
    return QCoreApplication::translate(Context, text)
        .arg(QString::fromUtf8(first.data(), static_cast<qsizetype>(first.size())),
             QString::fromUtf8(second.data(), static_cast<qsizetype>(second.size())))
        .toStdString();
}

bool is_locked(const SettingValue& value) { return value.call.lock != CallLock::None; }

// The predicate that a reuse names `name` and is locked (or unlocked when `locked` is false).
auto reuse_of(std::string_view name, bool locked) {
    return [name, locked](const SettingValue& reuse) { return reuse.value == name && is_locked(reuse) == locked; };
}

// The pending project where `edit` changed the unlocked reuse of `name` of every target that has one; these
// targets are marked changed.
template <class Edit>
PendingProject with_edited_reuses(PendingProject pending, std::string_view name, Edit edit) {
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        if (std::ranges::any_of(target.declared.precompile_reuse, reuse_of(name, false))) {
            edit(target);
            pending.changed_targets.insert(target.name);
        }
    }
    pending.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    return pending;
}

}  // namespace

std::expected<void, std::string> check_no_locked_reuse(const PendingProject& pending, std::string_view name) {
    for (const auto& target : pending.project.targets()) {
        if (std::ranges::any_of(target.declared.precompile_reuse, reuse_of(name, true))) {
            return std::unexpected{message(QT_TRANSLATE_NOOP("PrecompileReuseCleanup",
                                                             "The reuse of the precompiled headers of %1 by %2 is "
                                                             "locked: it is kept as written"),
                                           name, target.name)};
        }
    }
    return {};
}

PendingProject with_renamed_reuses(PendingProject pending, std::string_view name, const std::string& new_name) {
    return with_edited_reuses(std::move(pending), name, [&](Target& target) {
        for (auto& reuse : target.declared.precompile_reuse | std::views::filter(reuse_of(name, false))) {
            reuse.value = new_name;
        }
    });
}

PendingProject without_reuses_of(PendingProject pending, std::string_view name) {
    std::vector<std::string> warnings;
    auto result = with_edited_reuses(std::move(pending), name, [&](Target& target) {
        std::erase_if(target.declared.precompile_reuse, reuse_of(name, false));
        warnings.push_back(message(
            QT_TRANSLATE_NOOP("PrecompileReuseCleanup", "%1 reused the precompiled headers of %2: the reuse is removed"),
            target.name, name));
    });
    std::ranges::move(warnings, std::back_inserter(result.warnings));
    return result;
}

}  // namespace agentic_cmake::tool
