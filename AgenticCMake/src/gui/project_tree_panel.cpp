#include "gui/project_tree_panel.h"

#include <optional>
#include <utility>

#include <QApplication>
#include <QCoreApplication>
#include <QDropEvent>
#include <QFont>
#include <QMenu>
#include <QMetaObject>
#include <QSignalBlocker>

#include "gui/tree_drop.h"

namespace agentic_cmake::gui {

using model::NodeKind;
using model::ProjectTreeModel;

namespace {

// The node of the project tree icons, under `parent`, whose value is this directory path; invalid when none.
QModelIndex directory_node(const QAbstractItemModel& icons, const std::string& path, const QModelIndex& parent = {}) {
    for (int row = 0; row < icons.rowCount(parent); ++row) {
        const auto child = icons.index(row, 0, parent);
        if (target_name(child).empty() && child.data(ProjectTreeModel::ValueRole).toString().toStdString() == path) {
            return child;
        }
        if (const auto found = directory_node(icons, path, child); found.isValid()) {
            return found;
        }
    }
    return {};
}

// "Condition…" on a directory of the project that has a parent; none on the top-level directory.
std::optional<TreeMenuEntry> condition_entry(const model::Project& project, const QModelIndex& index,
                                             bool read_only) {
    const auto path = index.data(ProjectTreeModel::ValueRole).toString().toStdString();
    const auto found = model::directory_index(project, path);
    if (!found) {
        return std::nullopt;
    }
    const auto& directory = project.directories()[*found];
    if (!directory.parent || directory.external) {
        return std::nullopt;
    }
    return TreeMenuEntry{.action = TreeAction::DirectoryCondition,
                         .text = QCoreApplication::translate("ProjectTreePanel", "Condition…"),
                         .enabled = !read_only && directory.condition_editable};
}

}  // namespace

QStyle::StandardPixmap icon_of(model::NodeKind kind) {
    return kind == NodeKind::Directory ? QStyle::SP_DirIcon : QStyle::SP_FileIcon;
}

QVariant ProjectTreeIcons::data(const QModelIndex& index, int role) const {
    if (index.isValid() && role == Qt::FontRole) {
        QFont font;
        font.setBold(QIdentityProxyModel::data(index, role).toBool());
        return font;
    }
    if (!index.isValid() || (role != Qt::DecorationRole && role != TargetRole)) {
        return QIdentityProxyModel::data(index, role);
    }
    const auto& tree = static_cast<const ProjectTreeModel&>(*sourceModel());
    const auto kind = tree.kind(mapToSource(index));
    if (role == TargetRole) {
        return kind != NodeKind::Directory ? QIdentityProxyModel::data(index, ProjectTreeModel::ValueRole) : QString{};
    }
    return QApplication::style()->standardIcon(icon_of(kind));
}

Qt::ItemFlags ProjectTreeIcons::flags(const QModelIndex& index) const {
    const auto flags = QIdentityProxyModel::flags(index);
    return can_drag(index, read_only_) ? flags | Qt::ItemIsDragEnabled : flags;
}

void ProjectTreeIcons::set_read_only(bool read_only) { read_only_ = read_only; }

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

QModelIndex kept_node(const QAbstractItemModel& icons, const std::string& target, const std::string& directory) {
    return target.empty() ? directory_node(icons, directory) : target_index(icons, target);
}

std::vector<TreeMenuEntry> tree_menu_entries(const QModelIndex& index, bool read_only, const model::Project& project) {
    if (!index.isValid()) {
        return {};
    }
    const bool enabled = !read_only && index.data(ProjectTreeModel::EditableRole).toBool();
    if (target_name(index).empty()) {
        std::vector<TreeMenuEntry> entries{{.action = TreeAction::NewTarget,
                                            .text = QCoreApplication::translate("ProjectTreePanel", "New target…"),
                                            .enabled = enabled}};
        if (auto condition = condition_entry(project, index, read_only)) {
            entries.push_back(std::move(*condition));
        }
        return entries;
    }
    return {{.action = TreeAction::DeleteTarget,
             .text = QCoreApplication::translate("ProjectTreePanel", "Delete target"),
             .enabled = enabled}};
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
    connect(ui_.tree, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& position) { show_menu(position); });
    ui_.tree->viewport()->installEventFilter(this);
}

void ProjectTreePanel::show_project(const model::Project& project, const std::filesystem::path& source_folder,
                                    const model::ChangedTargets& changed,
                                    const model::ChangedDirectories& changed_directories) {
    const auto current = selection_.currentIndex();
    const auto current_target = target_name(current);
    const auto followed = model::followed_target(project_, project, current_target);
    const auto directory = current.data(ProjectTreeModel::ValueRole).toString().toStdString();
    auto model = std::make_unique<ProjectTreeModel>(project, source_folder, changed, changed_directories);
    icons_.setSourceModel(model.get());
    model_ = std::move(model);
    project_ = project;
    ui_.tree->expandAll();
    if (!current.isValid()) {
        return;
    }
    if (current_target.empty() || followed == current_target) {
        keep_current(kept_node(icons_, current_target, directory));
    } else if (!followed.empty()) {
        selection_.setCurrentIndex(target_index(icons_, followed), QItemSelectionModel::ClearAndSelect);
    }
}

void ProjectTreePanel::set_read_only(bool read_only) {
    read_only_ = read_only;
    icons_.set_read_only(read_only);
}

void ProjectTreePanel::on_action(ActionCallback callback) { action_ = std::move(callback); }

QItemSelectionModel& ProjectTreePanel::selection_model() { return selection_; }

// The node is the one the panels already show: they are not told.
void ProjectTreePanel::keep_current(const QModelIndex& node) {
    if (!node.isValid()) {
        return;
    }
    const QSignalBlocker blocker{selection_};
    selection_.setCurrentIndex(node, QItemSelectionModel::ClearAndSelect);
}

void ProjectTreePanel::show_menu(const QPoint& position) {
    const auto index = ui_.tree->indexAt(position);
    const auto entries = tree_menu_entries(index, read_only_, project_);
    if (entries.empty()) {
        return;
    }
    QMenu menu;
    for (const auto& entry : entries) {
        auto* action = menu.addAction(entry.text);
        action->setEnabled(entry.enabled);
        connect(action, &QAction::triggered, this, [this, entry, index] {
            if (action_) {
                action_({.action = entry.action,
                         .value = index.data(ProjectTreeModel::ValueRole).toString().toStdString(),
                         .destination = {}});
            }
        });
    }
    menu.exec(ui_.tree->viewport()->mapToGlobal(position));
}

// The dragged node is the current one: a press on a node makes it current before the drag starts.
bool ProjectTreePanel::eventFilter(QObject* watched, QEvent* event) {
    const auto type = event->type();
    if (watched != ui_.tree->viewport() ||
        (type != QEvent::DragEnter && type != QEvent::DragMove && type != QEvent::Drop)) {
        return QWidget::eventFilter(watched, event);
    }
    auto& drop = static_cast<QDropEvent&>(*event);
    const auto over = ui_.tree->indexAt(drop.position().toPoint());
    if (drop.source() != ui_.tree) {
        drop.ignore();
    } else if (type == QEvent::Drop) {
        handle_drop(drop, over);
    } else if (type == QEvent::DragEnter || can_drop(ui_.tree->currentIndex(), over)) {
        drop.acceptProposedAction();
    } else {
        drop.ignore();
    }
    return true;
}

// The tree only asks the move: the tools change the project, then the tree shows it. The move is asked once the
// drag has ended, since showing the project replaces the model of the view.
void ProjectTreePanel::handle_drop(QDropEvent& event, const QModelIndex& over) {
    const auto request = drop_request(ui_.tree->currentIndex(), over);
    if (!request) {
        event.ignore();
        return;
    }
    event.setDropAction(Qt::CopyAction);
    event.accept();
    QMetaObject::invokeMethod(this, [this, move = *request] {
        if (action_) {
            action_(move);
        }
    }, Qt::QueuedConnection);
}

}  // namespace agentic_cmake::gui
