#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <QIdentityProxyModel>
#include <QStyle>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/project_tree_model.h"
#include "ui_project_tree_panel.h"

namespace agentic_cmake::gui {

// The style icon of a node of the project tree.
QStyle::StandardPixmap icon_of(model::NodeKind kind);

// Adds the folder and file icons of the style to the project tree model.
class ProjectTreeIcons : public QIdentityProxyModel {
public:
    QVariant data(const QModelIndex& index, int role) const override;
};

// The panel of the project tree; it reports the directory or target the user selects.
class ProjectTreePanel : public QWidget {
public:
    using Listener = std::function<void(const std::string&)>;

    explicit ProjectTreePanel(QWidget* parent = nullptr);

    void show_project(const model::Project& project, const std::filesystem::path& source_folder);

    void on_target_selected(Listener listener);
    void on_directory_selected(Listener listener);

    // Selects the target's node without notifying the listeners.
    void select_target(const std::string& name);

private:
    void notify(const QModelIndex& current) const;

    Ui::ProjectTreePanel ui_;
    ProjectTreeIcons icons_;
    std::unique_ptr<model::ProjectTreeModel> model_;
    Listener target_listener_;
    Listener directory_listener_;
    bool silent_ = false;
};

}  // namespace agentic_cmake::gui
