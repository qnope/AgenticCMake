#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <QIdentityProxyModel>
#include <QItemSelectionModel>
#include <QString>
#include <QStyle>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "ui_project_tree_panel.h"

namespace agentic_cmake::gui {

// The style icon of a node of the project tree.
QStyle::StandardPixmap icon_of(model::NodeKind kind);

// Adds the folder and file icons of the style to the project tree model, the target name of its nodes, and the
// bold font of its changed targets.
class ProjectTreeIcons : public QIdentityProxyModel {
public:
    // The name of a target node, an empty string for a directory node.
    static constexpr int TargetRole = model::ProjectTreeModel::ValueRole + 1;

    QVariant data(const QModelIndex& index, int role) const override;
    // A node that can be dragged (see can_drag) is drag enabled.
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    // Read-only: no node can be dragged.
    void set_read_only(bool read_only);

private:
    bool read_only_ = false;
};

// The target name of a node of the project tree icons, an empty string for a directory or no node.
std::string target_name(const QModelIndex& index);

// The node of this target in the project tree icons, under `parent`; invalid when there is none.
QModelIndex target_index(const QAbstractItemModel& icons, const std::string& name, const QModelIndex& parent = {});

// The node of the project tree icons to keep current when the tree shows a new project: the node of this target
// wherever it now is, or the node of this directory path when `target` is empty; invalid when there is none.
QModelIndex kept_node(const QAbstractItemModel& icons, const std::string& target, const std::string& directory);

// An action of the context menu of the project tree, or a move asked by a drop.
enum class TreeAction { NewTarget, DeleteTarget, DirectoryCondition, MoveTarget, MoveFolder };

// What the panel asks: the action with the value of its node (a directory path or a target name) and, for a move,
// the path of the folder where the node goes.
struct TreeRequest {
    TreeAction action = TreeAction::NewTarget;
    std::string value;
    std::string destination;
};

struct TreeMenuEntry {
    TreeAction action = TreeAction::NewTarget;
    QString text;
    bool enabled = false;
};

// The context menu of a node of the project tree: "New target…" on a directory, "Delete target" on a target,
// enabled when the node is editable and the project is not read-only; no entry without a node.
// A directory of `project` other than the top-level one also has "Condition…", enabled when its condition is
// editable and the project is not read-only.
std::vector<TreeMenuEntry> tree_menu_entries(const QModelIndex& index, bool read_only,
                                             const model::Project& project = {});

// The panel of the project tree; its view shows the current index of the shared selection model.
class ProjectTreePanel : public QWidget {
public:
    // Called by an entry of the context menu, or by a drop on a folder.
    using ActionCallback = std::function<void(const TreeRequest&)>;

    explicit ProjectTreePanel(QWidget* parent = nullptr);

    // Shows the project, the changed targets and directories in bold. The current node stays: the same directory,
    // or the same target (followed through a rename, see model::followed_target); the panels are told only when the
    // current target changes its name.
    void show_project(const model::Project& project, const std::filesystem::path& source_folder,
                      const model::ChangedTargets& changed = {},
                      const model::ChangedDirectories& changed_directories = {});
    // Read-only: the entries of the context menu are disabled and no node can be dragged.
    void set_read_only(bool read_only);
    void on_action(ActionCallback callback);

    // The selection model over the project tree icons that the other panels share; it lives as long as the panel.
    [[nodiscard]] QItemSelectionModel& selection_model();

private:
    void keep_current(const QModelIndex& node);
    void show_menu(const QPoint& position);
    // Accepts a drag of a node of the tree over a folder where it can be dropped, and asks the move of a drop.
    bool eventFilter(QObject* watched, QEvent* event) override;
    void handle_drop(QDropEvent& event, const QModelIndex& over);

    Ui::ProjectTreePanel ui_;
    ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    std::unique_ptr<model::ProjectTreeModel> model_;
    model::Project project_;
    bool read_only_ = false;
    ActionCallback action_;
};

}  // namespace agentic_cmake::gui
