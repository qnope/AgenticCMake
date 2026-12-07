#include "tool/precompile_reuse_edits.h"

#include <QCoreApplication>
#include <QString>

#include <algorithm>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "model/project.h"

namespace agentic_cmake::tool {

namespace {

using Check = std::expected<void, std::string>;

// Every message is translated in the context "PrecompileReuseEdits"; its literals are marked with
// QT_TRANSLATE_NOOP.
constexpr auto Context = "PrecompileReuseEdits";

std::unexpected<std::string> refused(const char* text, std::string_view first, std::string_view second = {}) {
    const auto to_qt = [](std::string_view text) {
        return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
    };
    auto message = QCoreApplication::translate(Context, text).arg(to_qt(first));
    if (!second.empty()) {
        message = message.arg(to_qt(second));
    }
    return std::unexpected{message.toStdString()};
}

// The target, when it is a target of the project that may have precompiled headers: not external, not an
// interface library.
std::expected<Target, std::string> compiled_target(const PendingProject& pending, std::string_view name) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits", "There is no target %1"), name);
    }
    if (target->external) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits", "%1 is not part of the project and cannot be edited"),
                       name);
    }
    if (target->type == TargetType::InterfaceLibrary) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits",
                                         "The interface library %1 has no precompiled headers to reuse or share"),
                       name);
    }
    return *target;
}

// Whether the current reuse of the target, if any, may be replaced or removed.
Check check_reuse_unlocked(const Target& target) {
    const auto locked = [](const SettingValue& reuse) { return reuse.call.lock != CallLock::None; };
    if (std::ranges::any_of(target.declared.precompile_reuse, locked)) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits",
                                         "The reuse of precompiled headers of %1 is locked: it is kept as written"),
                       target.name);
    }
    return {};
}

// Whether the target may reuse the precompiled headers of `other`.
Check check_reusable(const Target& target, const Target& other) {
    if (other.name == target.name) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits", "%1 cannot reuse its own precompiled headers"),
                       target.name);
    }
    if (!target.declared.precompile_headers.empty()) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits",
                                         "%1 has precompiled headers of its own: remove them first"),
                       target.name);
    }
    if (other.declared.precompile_headers.empty()) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits",
                                         "%1 has no precompiled header of its own: %2 cannot reuse it"),
                       other.name, target.name);
    }
    return check_reuse_unlocked(target);
}

// The pending project with `target` in place of the target of the same name, marked changed.
PendingProject with_target(const PendingProject& pending, const Target& target) {
    auto result = pending;
    auto targets = pending.project.targets();
    std::ranges::replace_if(targets, [&](const Target& old) { return old.name == target.name; }, target);
    result.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    result.changed_targets.insert(target.name);
    return result;
}

}  // namespace

EditResult set_precompile_reuse(const PendingProject& pending, std::string_view name, std::string_view other_name) {
    auto target = compiled_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    const auto other = compiled_target(pending, other_name);
    if (!other) {
        return std::unexpected{other.error()};
    }
    if (auto checked = check_reusable(*target, *other); !checked) {
        return std::unexpected{checked.error()};
    }
    target->declared.precompile_reuse = {SettingValue{.value = other->name}};
    return with_target(pending, *target);
}

EditResult remove_precompile_reuse(const PendingProject& pending, std::string_view name) {
    auto target = compiled_target(pending, name);
    if (!target) {
        return std::unexpected{target.error()};
    }
    if (target->declared.precompile_reuse.empty()) {
        return refused(QT_TRANSLATE_NOOP("PrecompileReuseEdits", "%1 reuses no precompiled headers"), name);
    }
    if (auto checked = check_reuse_unlocked(*target); !checked) {
        return std::unexpected{checked.error()};
    }
    target->declared.precompile_reuse.clear();
    return with_target(pending, *target);
}

}  // namespace agentic_cmake::tool
