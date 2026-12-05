#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "gui/target_header.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "ui_target_details_panel.h"

namespace agentic_cmake::gui {

// The text the Target panel shows when the current index is no target.
QString no_target_text();

// Keeps the Target panel on the current index of the shared selection model of the project tree: a target node
// gives its header and details; an activated link to a project target becomes the current index.
class TargetSelectionLink : public QObject {
public:
    // Called each time the header and the details change.
    using Changed = std::function<void()>;

    TargetSelectionLink(QItemSelectionModel& selection, Changed changed);
    ~TargetSelectionLink() override;

    // The project whose targets are shown; nothing is selected any more.
    void set_project(model::Project project);

    // The header of the current target; none when the current index is no target.
    [[nodiscard]] const std::optional<TargetHeader>& header() const;
    // The details of the current target; null when the current index is no target.
    [[nodiscard]] model::TargetDetailsModel* details() const;

    // The user activated this row of the details: a link to a project target makes it the current index.
    void activate(const QModelIndex& details_index);

private:
    void show_node(const QModelIndex& current);

    QPointer<QItemSelectionModel> selection_;
    Changed changed_;
    model::Project project_;
    std::optional<TargetHeader> header_;
    std::unique_ptr<model::TargetDetailsModel> details_;
};

// The panel of the current target: its header and the tree of its details, or "No target selected".
class TargetDetailsPanel : public QWidget {
public:
    explicit TargetDetailsPanel(QWidget* parent = nullptr);
    ~TargetDetailsPanel() override;

    // Links the panel to the shared selection model of the project tree, which outlives the panel.
    void set_selection_model(QItemSelectionModel& selection);

    // The project whose targets are shown; nothing is selected any more.
    void show_project(const model::Project& project);

private:
    void show_current();

    Ui::TargetDetailsPanel ui_;
    std::unique_ptr<TargetSelectionLink> link_;
};

}  // namespace agentic_cmake::gui
