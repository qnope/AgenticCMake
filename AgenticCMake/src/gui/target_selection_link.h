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
#include "tool/edit_commands.h"

namespace agentic_cmake::gui {

// The text the Target panel shows when the current index is no target.
QString no_target_text();

// Keeps the Target panel on the current index of the shared selection model of the project tree: a target node
// gives its header and details; an activated link to a project target becomes the current index.
// On an edit session, it shows the pending project, its details are editable, and it pushes the edits of the
// panel on the session; the panel follows a renamed target.
class TargetSelectionLink : public QObject {
public:
    // Called each time the header, the details or the pending edits change.
    using Changed = std::function<void()>;
    using EditDone = std::expected<void, std::string>;

    TargetSelectionLink(QItemSelectionModel& selection, Changed changed);
    ~TargetSelectionLink() override;

    // The project whose targets are shown, read-only; nothing is selected any more.
    void set_project(model::Project project);
    // The session whose pending project is shown, which outlives the link; nothing is selected any more.
    void set_session(tool::EditSession& session);
    // Read-only: neither the details nor the panel can edit.
    void set_read_only(bool read_only);

    // The header of the current target; none when the current index is no target.
    [[nodiscard]] const std::optional<TargetHeader>& header() const;
    // The details of the current target; null when the current index is no target.
    [[nodiscard]] model::TargetDetailsModel* details() const;
    // The current target, as the shown project has it.
    [[nodiscard]] std::optional<model::Target> target() const;
    // The session; null when the project is read-only.
    [[nodiscard]] const tool::EditSession* session() const;
    [[nodiscard]] EditControls controls(bool removable_selection) const;

    // The user activated this row of the details: a link to a project target makes it the current index.
    void activate(const QModelIndex& details_index);

    // The edits of the current target, pushed on the session; a refused edit gives its error message.
    EditDone rename(const std::string& name);
    EditDone change_type(model::TargetType type);
    // Adds an empty value, and gives its row in the details to edit.
    std::expected<QModelIndex, std::string> add_empty_value(model::SettingCategory category);
    EditDone add_link(const std::string& name);
    // `path` is relative to the directory of the target.
    EditDone add_source(const std::string& path);
    EditDone link_package(const model::LinkedPackage& package);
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
    EditDone push(const char* text, const tool::EditSession::Edit& edit);
    // Pushes an edit of a cell of the details on the session; false when it is refused.
    bool push_value_edit(const std::string& text, const model::ValueEdit& edit);

    QPointer<QItemSelectionModel> selection_;
    Changed changed_;
    model::Project project_;
    tool::EditSession* session_ = nullptr;
    bool read_only_ = false;
    std::string target_name_;
    std::optional<TargetHeader> header_;
    std::unique_ptr<model::TargetDetailsModel> details_;
    // Lets the listener of a session know whether the link still lives and still shows this session.
    std::shared_ptr<TargetSelectionLink*> alive_;
};

}  // namespace agentic_cmake::gui
