#include "gui/project_tree_panel.h"

#include <utility>

#include <QApplication>

#include "model/project.h"

namespace agentic_cmake::gui {

using model::NodeKind;
using model::ProjectTreeModel;

QStyle::StandardPixmap icon_of(model::NodeKind kind) {
    return kind == NodeKind::Directory ? QStyle::SP_DirIcon : QStyle::SP_FileIcon;
}

QVariant ProjectTreeIcons::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || (role != Qt::DecorationRole && role != TargetRole)) {
        return QIdentityProxyModel::data(index, role);
    }
    const auto& tree = static_cast<const ProjectTreeModel&>(*sourceModel());
    const auto kind = tree.kind(mapToSource(index));
    if (role == TargetRole) {
        return kind == NodeKind::Target ? QIdentityProxyModel::data(index, ProjectTreeModel::ValueRole) : QString{};
    }
    return QApplication::style()->standardIcon(icon_of(kind));
}

std::string target_name(const QModelIndex& index) {
    return index.data(ProjectTreeIcons::TargetRole).toString().toStdString();
}

// QIdentityProxyModel::match() searches the source model, which has no TargetRole: the search walks the icons.
QModelIndex target_index(const QAbstractItemModel& icons, const std::string& name, const QModelIndex& parent) {
    for (int row = 0; row < icons.rowCount(parent); ++row) {
        const auto child = icons.index(row, 0, parent);
        if (target_name(child) == name) {
            return child;
        }
        if (const auto found = target_index(icons, name, child); found.isValid()) {
            return found;
        }
    }
    return {};
}

ProjectTreePanel::ProjectTreePanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.tree->setModel(&icons_);
    // The view made its own selection model; it shows the shared one instead.
    auto* own_selection = ui_.tree->selectionModel();
    ui_.tree->setSelectionModel(&selection_);
    delete own_selection;
    connect(&selection_, &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex& current) { ui_.tree->scrollTo(current); });
}

void ProjectTreePanel::show_project(const model::Project& project, const std::filesystem::path& source_folder) {
    auto model = std::make_unique<ProjectTreeModel>(project, source_folder);
    icons_.setSourceModel(model.get());
    model_ = std::move(model);
    ui_.tree->expandAll();
}

QItemSelectionModel& ProjectTreePanel::selection_model() { return selection_; }

}  // namespace agentic_cmake::gui
