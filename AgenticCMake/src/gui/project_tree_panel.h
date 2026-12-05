#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include <QIdentityProxyModel>
#include <QItemSelectionModel>
#include <QStyle>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/project_tree_model.h"
#include "ui_project_tree_panel.h"

namespace agentic_cmake::gui {

// The style icon of a node of the project tree.
QStyle::StandardPixmap icon_of(model::NodeKind kind);

// Adds the folder and file icons of the style to the project tree model, and the target name of its nodes.
class ProjectTreeIcons : public QIdentityProxyModel {
public:
    // The name of a target node, an empty string for a directory node.
    static constexpr int TargetRole = model::ProjectTreeModel::ValueRole + 1;

    QVariant data(const QModelIndex& index, int role) const override;
};

// The target name of a node of the project tree icons, an empty string for a directory or no node.
std::string target_name(const QModelIndex& index);

// The node of this target in the project tree icons, under `parent`; invalid when there is none.
QModelIndex target_index(const QAbstractItemModel& icons, const std::string& name, const QModelIndex& parent = {});

// The panel of the project tree; its view shows the current index of the shared selection model.
class ProjectTreePanel : public QWidget {
public:
    explicit ProjectTreePanel(QWidget* parent = nullptr);

    void show_project(const model::Project& project, const std::filesystem::path& source_folder);

    // The selection model over the project tree icons that the other panels share; it lives as long as the panel.
    [[nodiscard]] QItemSelectionModel& selection_model();

private:
    Ui::ProjectTreePanel ui_;
    ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    std::unique_ptr<model::ProjectTreeModel> model_;
};

}  // namespace agentic_cmake::gui
