#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_details_model.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"

// The helpers shared by the tests of the target details model wired to an edit session.
namespace agentic_cmake::tool::target_details_test {

using namespace agentic_cmake::model;

constexpr int ValueColumn = TargetDetailsModel::ValueColumn;
constexpr int VisibilityColumn = TargetDetailsModel::VisibilityColumn;

inline QString cell(const TargetDetailsModel& model, int row, int column, const QModelIndex& parent) {
    return model.data(model.index(row, column, parent), Qt::DisplayRole).toString();
}

inline SettingValue unlocked(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 2}};
}

inline SettingValue locked(std::string value, CallLock lock) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 3, .lock = lock}};
}

// `app` links `PRIVATE core` (unlocked) and has a definition `${DEFS}` (locked), a definition under
// a condition, one in another file; `iface` is an interface library; `ext` is external.
inline PendingProject sample_pending() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.links = {unlocked("core", Visibility::Private)};
    app.declared.compile_definitions = {locked("${DEFS}", CallLock::Written), locked("IN_IF", CallLock::Block),
                                        locked("ELSEWHERE", CallLock::OtherFile)};
    app.effective = TargetSettings{.links = {{"core", Visibility::None}}};
    Target iface{.name = "iface", .type = TargetType::InterfaceLibrary, .editable = true};
    iface.declared.include_directories = {unlocked("inc", Visibility::Interface)};
    Target ext{.name = "ext", .external = true};
    ext.declared.links = {unlocked("z", Visibility::Public)};
    return {.project = Project{{Directory{.source_path = ".", .targets = {"app", "core", "iface", "ext"}}},
                               {app, Target{.name = "core", .editable = true}, iface, ext}}};
}

// The value row (Value column) of the declared section whose value is `value`.
inline QModelIndex declared_value(const TargetDetailsModel& model, const QString& value) {
    const auto declared = model.index(0, 0);
    for (int category = 0; category < model.rowCount(declared); ++category) {
        const auto parent = model.index(category, 0, declared);
        for (int row = 0; row < model.rowCount(parent); ++row) {
            if (cell(model, row, ValueColumn, parent) == value) {
                return model.index(row, ValueColumn, parent);
            }
        }
    }
    return {};
}

inline bool bold(const TargetDetailsModel& model, const QModelIndex& index) {
    return model.data(index, Qt::FontRole).toBool();
}

// The details of targets of the session, wired as the Target panel wires them: a cell edit is pushed on the
// session, and each new pending project of the session is given to the model.
class EditableDetails : public ::testing::Test {
protected:
    TargetDetailsModel& details(std::string_view target) {
        auto& model = *models_.emplace_back(std::make_unique<TargetDetailsModel>(
            session_.pending(), session_.loaded(), target,
            [this](const std::string& text, const ValueEdit& edit) {
                return session_
                    .push_edit(text, [&](const PendingProject& pending) { return apply_value_edit(pending, edit); })
                    .has_value();
            }));
        session_.add_listener([this, shown = &model] { shown->set_pending(session_.pending(), session_.loaded()); });
        return model;
    }

    CommandStack stack_;
    EditSession session_{stack_, sample_pending()};
    // Destroyed before the session, whose listeners use them.
    std::vector<std::unique_ptr<TargetDetailsModel>> models_;
};

}  // namespace agentic_cmake::tool::target_details_test
