#pragma once

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QString>

#include "gui/fwd_decls.h"
#include "gui/target_edit_controls.h"
#include "gui/target_header.h"
#include "model/fwd_decls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_switch_state.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::gui {

// The text the Target panel shows when the current index is no target.
QString no_target_text();

// Keeps the Target panel on the current index of the shared selection model of the project tree: a target node
// gives its header and details; an activated link to a project target becomes the current index.
// On the tools of an editable project, it shows their pending project, its details are editable, and every edit of
// the panel is made through the tools; an edit made by the tools shows in it; the panel follows a renamed target.
class TargetSelectionLink : public QObject {
public:
    // Called each time the header, the details or the pending edits change.
    using Changed = std::function<void()>;
    using EditDone = std::expected<void, std::string>;

    TargetSelectionLink(QItemSelectionModel& selection, Changed changed);
    ~TargetSelectionLink() override;

    // The project whose targets are shown, read-only; nothing is selected any more.
    void set_project(model::Project project);
    // The tools whose pending project is shown and edited, which outlive the link; nothing is selected any more.
    // Once the tools have no session (a read-only project is opened), the link shows no project.
    void set_tools(tool::ProjectTools& tools);
    // Read-only: neither the details nor the panel can edit.
    void set_read_only(bool read_only);

    // The header of the current target; none when the current index is no target.
    [[nodiscard]] const std::optional<TargetHeader>& header() const;
    // The details of the current target; null when the current index is no target.
    [[nodiscard]] model::TargetDetailsModel* details() const;
    // The current target, as the shown project has it.
    [[nodiscard]] std::optional<model::Target> target() const;
    // The session of the tools; null when the project is read-only.
    [[nodiscard]] const tool::EditSession* session() const;
    [[nodiscard]] EditControls controls(bool removable_selection) const;
    // The AUTO* switches of the current target, or of the project on the root directory; none on another node.
    // Disabled when the project is read-only.
    [[nodiscard]] std::optional<model::QtSwitchStates> qt_switches() const;

    // The user activated this row of the details: a link to a project target makes it the current index.
    void activate(const QModelIndex& details_index);

    // The edits of the current target, made through the tools; a refused edit gives its error message.
    EditDone rename(const std::string& name);
    EditDone change_type(model::TargetType type);
    // Adds an empty value, and gives its row in the details to edit.
    std::expected<QModelIndex, std::string> add_empty_value(model::SettingCategory category);
    // Adds the proposed alias of the target, and gives its row in the details to edit.
    std::expected<QModelIndex, std::string> add_alias();
    EditDone add_link(const std::string& name);
    // `path` is relative to the directory of the target.
    EditDone add_source(const std::string& path);
    EditDone link_package(const model::LinkedPackage& package);
    // Links what the link package dialog gives: its vcpkg package, or its Qt modules.
    EditDone link(const LinkPackageFields& fields);
    // Turns an AUTO* switch of the current target, or of the project on the root directory.
    EditDone set_qt_auto(model::QtAuto which, bool on);
    // Removes the unlocked values among these rows of the details, as one command.
    EditDone remove(const QList<QModelIndex>& rows);
    // Undoes the edits pushed since the last Apply.
    void cancel();

private:
    [[nodiscard]] const model::Project& project() const;
    // The visibility of a value added to the current target.
    [[nodiscard]] model::Visibility new_value_visibility() const;
    void show_node(const QModelIndex& current);
    void show_target(std::string_view name);
    void pending_changed();
    // The tools when the current target can be edited; the message of the refusal otherwise.
    [[nodiscard]] std::expected<tool::ProjectTools*, std::string> editing_tools() const;
    // The unlocked row of the details that holds this added value; the message of the refusal when it was refused.
    [[nodiscard]] std::expected<QModelIndex, std::string> added_row(EditDone done, model::SettingCategory category,
                                                                    const std::string& value) const;
    // Makes an edit of a cell of the details through the tools; false when it is refused.
    bool edit_value(const model::ValueEdit& edit);

    QPointer<QItemSelectionModel> selection_;
    Changed changed_;
    model::Project project_;
    tool::ProjectTools* tools_ = nullptr;
    // The tools the link listens to, so that it adds its listener to them once.
    const tool::ProjectTools* listened_ = nullptr;
    bool read_only_ = false;
    std::string target_name_;
    // The current node is the root directory of the project.
    bool root_directory_ = false;
    std::optional<TargetHeader> header_;
    std::unique_ptr<model::TargetDetailsModel> details_;
    // Lets the listener of the tools know whether the link still lives and still shows these tools.
    std::shared_ptr<TargetSelectionLink*> alive_;
};

}  // namespace agentic_cmake::gui
