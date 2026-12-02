#include "gui/project_tree_panel.h"

#include <utility>

#include <QApplication>
#include <QItemSelectionModel>

#include "model/project.h"

namespace agentic_cmake::gui {

using model::NodeKind;
using model::ProjectTreeModel;

QStyle::StandardPixmap icon_of(model::NodeKind kind) {
    return kind == NodeKind::Directory ? QStyle::SP_DirIcon : QStyle::SP_FileIcon;
}

QVariant ProjectTreeIcons::data(const QModelIndex& index, int role) const {
    if (role != Qt::DecorationRole || !index.isValid()) {
        return QIdentityProxyModel::data(index, role);
    }
    const auto& tree = static_cast<const ProjectTreeModel&>(*sourceModel());
    return QApplication::style()->standardIcon(icon_of(tree.kind(mapToSource(index))));
}

ProjectTreePanel::ProjectTreePanel(QWidget* parent) : QWidget(parent) { ui_.setupUi(this); }

void ProjectTreePanel::show_project(const model::Project& project, const std::filesystem::path& source_folder) {
    auto model = std::make_unique<ProjectTreeModel>(project, source_folder);
    icons_.setSourceModel(model.get());
    ui_.tree->setModel(&icons_);
    model_ = std::move(model);
    ui_.tree->expandAll();
    connect(ui_.tree->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex& current) { notify(current); });
}

void ProjectTreePanel::on_target_selected(Listener listener) { target_listener_ = std::move(listener); }

void ProjectTreePanel::on_directory_selected(Listener listener) { directory_listener_ = std::move(listener); }

void ProjectTreePanel::select_target(const std::string& name) {
    if (!model_) {
        return;
    }
    const auto index = icons_.mapFromSource(model_->find_target(name));
    silent_ = true;
    ui_.tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    ui_.tree->scrollTo(index);
    silent_ = false;
}

void ProjectTreePanel::notify(const QModelIndex& current) const {
    if (silent_ || !current.isValid()) {
        return;
    }
    const auto& listener =
        model_->kind(icons_.mapToSource(current)) == NodeKind::Target ? target_listener_ : directory_listener_;
    if (listener) {
        listener(model_->value(icons_.mapToSource(current)));
    }
}

}  // namespace agentic_cmake::gui
