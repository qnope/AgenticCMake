#include "tool/target_tools.h"

#include <algorithm>
#include <functional>
#include <utility>

#include <QCoreApplication>

#include "tool/project_edits.h"
#include "tool/target_structure_edits.h"

namespace agentic_cmake::tool {

namespace {

// The undo texts are those of the Target panel; with the messages, they are translated in the context
// "TargetTools".
constexpr auto Context = "TargetTools";

QString translated(const char* text) { return QCoreApplication::translate(Context, text); }

}  // namespace

TargetTools::TargetTools(EditSession& session) : session_(&session) {}

TargetTools::Result TargetTools::create_target(const NewTarget& request) {
    return session_->push_edit(translated(QT_TRANSLATE_NOOP("TargetTools", "New target")).toStdString(),
                               [&](const PendingProject& pending) { return tool::create_target(pending, request); });
}

TargetTools::Result TargetTools::delete_target(std::string_view target) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Delete target"), target,
                [&](const PendingProject& pending) { return tool::delete_target(pending, target); });
}

TargetTools::Result TargetTools::rename_target(std::string_view target, const std::string& new_name) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Rename target"), target,
                [&](const PendingProject& pending) { return tool::rename_target(pending, target, new_name); });
}

TargetTools::Result TargetTools::change_target_type(std::string_view target, TargetType type) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Change target type"), target,
                [&](const PendingProject& pending) { return tool::change_type(pending, target, type); });
}

// The Target panel adds a link with "Add link", and a value of any other category with "Add value".
TargetTools::Result TargetTools::add_value(std::string_view target, SettingCategory category, std::string value,
                                           Visibility visibility) {
    const auto* text = category == SettingCategory::Links ? QT_TRANSLATE_NOOP("TargetTools", "Add link")
                                                          : QT_TRANSLATE_NOOP("TargetTools", "Add value");
    return push(text, target, [&](const PendingProject& pending) {
        return tool::add_value(pending, target, category, value, visibility);
    });
}

TargetTools::Result TargetTools::remove_value(std::string_view target, SettingCategory category, std::size_t index) {
    return remove_values(target, {{category, index}});
}

// The values are removed from the last index of a category, so that each index still names the value given.
TargetTools::Result TargetTools::remove_values(std::string_view target, std::vector<ValueRef> values) {
    std::ranges::sort(values, std::greater{},
                      [](const ValueRef& value) { return std::pair{value.category, value.index}; });
    const auto duplicates = std::ranges::unique(values);
    values.erase(duplicates.begin(), duplicates.end());
    return push(QT_TRANSLATE_NOOP("TargetTools", "Remove values"), target, [&](const PendingProject& pending) {
        EditResult result = pending;
        for (const auto& value : values) {
            result = result.and_then([&](const PendingProject& edited) {
                return tool::remove_value(edited, target, value.category, value.index);
            });
        }
        return result;
    });
}

TargetTools::Result TargetTools::change_value(std::string_view target, SettingCategory category, std::size_t index,
                                              std::string value) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Change value"), target, [&](const PendingProject& pending) {
        return tool::change_value(pending, target, category, index, value);
    });
}

TargetTools::Result TargetTools::change_visibility(std::string_view target, SettingCategory category,
                                                   std::size_t index, Visibility visibility) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Change visibility"), target, [&](const PendingProject& pending) {
        return tool::change_visibility(pending, target, category, index, visibility);
    });
}

TargetTools::Result TargetTools::add_source(std::string_view target, const std::string& path) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Add source"), target,
                [&](const PendingProject& pending) { return tool::add_source(pending, target, path); });
}

TargetTools::Result TargetTools::link_package(std::string_view target, const LinkedPackage& package,
                                              Visibility visibility) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Link package"), target, [&](const PendingProject& pending) {
        return tool::link_package(pending, target, package, visibility);
    });
}

TargetTools::Result TargetTools::set_condition(std::string_view target, SettingCategory category, std::size_t index,
                                               const ConditionRequest& request) {
    return push(QT_TRANSLATE_NOOP("TargetTools", "Set condition"), target, [&](const PendingProject& pending) {
        return tool::set_condition(pending, target, category, index, request);
    });
}

TargetTools::Result TargetTools::set_directory_condition(std::string_view source_path,
                                                         const std::optional<cmake::BlockCondition>& condition) {
    return session_->push_edit(
        translated(QT_TRANSLATE_NOOP("TargetTools", "Set directory condition")).toStdString(),
        [&](const PendingProject& pending) { return tool::set_directory_condition(pending, source_path, condition); });
}

TargetTools::Result TargetTools::push(const char* text, std::string_view target, const EditSession::Edit& edit) {
    if (!session_->pending().project.find_target(target)) {
        return std::unexpected{translated(QT_TRANSLATE_NOOP("TargetTools", "Unknown target %1"))
                                   .arg(QString::fromUtf8(target.data(), static_cast<qsizetype>(target.size())))
                                   .toStdString()};
    }
    return session_->push_edit(translated(text).toStdString(), edit);
}

}  // namespace agentic_cmake::tool
