#include "model/project_tree_model.h"

#include <algorithm>
#include <utility>

#include <QString>
#include <QVariant>

#include "model/project.h"

namespace agentic_cmake::model {

namespace {

ProjectTreeModel::Roles roles() {
    return {{Qt::DisplayRole, [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.label)}; }},
            {ProjectTreeModel::ValueRole,
             [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.value)}; }}};
}

// Adds the directory, then its subdirectories, then its targets sorted by name.
void add_directory(ProjectNode& parent, const Project& project, std::size_t directory_id, std::string label) {
    const auto& directory = project.directories()[directory_id];
    auto& node = parent.add(NodeKind::Directory, std::move(label), directory.source_path);
    for (const auto subdirectory : directory.subdirectories) {
        const auto& path = project.directories()[subdirectory].source_path;
        add_directory(node, project, subdirectory, std::filesystem::path{path}.filename().string());
    }
    auto targets = directory.targets;
    std::ranges::sort(targets);
    for (auto& target : targets) {
        node.add(NodeKind::Target, target, target);
    }
}

// The invisible root, whose only child is the project folder.
std::unique_ptr<ProjectNode> root_of(const Project& project, const std::filesystem::path& source_folder) {
    auto root = std::make_unique<ProjectNode>(NodeKind::Directory, std::string{}, std::string{}, nullptr);
    const auto& directories = project.directories();
    const auto top = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
    if (top != directories.end()) {
        add_directory(*root, project, static_cast<std::size_t>(top - directories.begin()),
                      source_folder.filename().string());
    }
    return root;
}

}  // namespace

ProjectNode::ProjectNode(NodeKind node_kind, std::string node_label, std::string node_value,
                         ProjectNode* parent_node)
    : kind(node_kind), label(std::move(node_label)), value(std::move(node_value)), owner(parent_node) {}

ProjectNode& ProjectNode::add(NodeKind node_kind, std::string node_label, std::string node_value) {
    return *nodes.emplace_back(
        std::make_unique<ProjectNode>(node_kind, std::move(node_label), std::move(node_value), this));
}

ProjectTreeModel::ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder)
    : TreeModel(root_of(project, source_folder), roles()) {}

NodeKind ProjectTreeModel::kind(const QModelIndex& index) const { return node(index).kind; }

std::string ProjectTreeModel::value(const QModelIndex& index) const { return node(index).value; }

QModelIndex ProjectTreeModel::find_target(const std::string& name) const {
    return find([&](const ProjectNode& node) { return node.kind == NodeKind::Target && node.value == name; });
}

}  // namespace agentic_cmake::model
