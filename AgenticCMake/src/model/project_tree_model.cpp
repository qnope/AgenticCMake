#include "model/project_tree_model.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QString>
#include <QVariant>

#include "model/project.h"

namespace agentic_cmake::model {

namespace {

QVariant tool_tip(const ProjectNode& node) {
    if (!node.conditional) {
        return {};
    }
    return QCoreApplication::translate("ProjectTreeModel",
                                       "Conditional: defined under a condition that cannot be decided without cmake");
}

ProjectTreeModel::Roles roles() {
    return {{Qt::DisplayRole, [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.label)}; }},
            {ProjectTreeModel::ValueRole,
             [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.value)}; }},
            {Qt::ToolTipRole, tool_tip}};
}

// Whether the project has a target of this name whose flag is set.
bool has_flag(const Project& project, const std::string& name, bool Target::* flag) {
    const auto target = project.find_target(name);
    return target && (*target).*flag;
}

void add_targets_sorted(ProjectNode& node, const Project& project, std::vector<std::string> targets) {
    std::ranges::sort(targets);
    for (auto& target : targets) {
        node.add(NodeKind::Target, target, target).conditional = has_flag(project, target, &Target::conditional);
    }
}

// Adds the directory, then its subdirectories, then its targets sorted by name; external ones are left out.
ProjectNode& add_directory(ProjectNode& parent, const Project& project, std::size_t directory_id, std::string label) {
    const auto& directory = project.directories()[directory_id];
    auto& node = parent.add(NodeKind::Directory, std::move(label), directory.source_path);
    for (const auto subdirectory : directory.subdirectories) {
        const auto& sub = project.directories()[subdirectory];
        if (!sub.external) {
            add_directory(node, project, subdirectory, std::filesystem::path{sub.source_path}.filename().string());
        }
    }
    auto targets = directory.targets;
    std::erase_if(targets, [&](const std::string& name) { return has_flag(project, name, &Target::external); });
    add_targets_sorted(node, project, std::move(targets));
    return node;
}

// Adds the folder "External dependencies" with the external targets sorted by name, if there is any.
void add_external_folder(ProjectNode& project_folder, const Project& project) {
    std::vector<std::string> names;
    for (const auto& target : project.targets()) {
        if (target.external) {
            names.push_back(target.name);
        }
    }
    if (names.empty()) {
        return;
    }
    const auto label = QCoreApplication::translate("ProjectTreeModel", "External dependencies").toStdString();
    add_targets_sorted(project_folder.add(NodeKind::Directory, label, std::string{}), project, std::move(names));
}

// The invisible root, whose only child is the project folder.
std::unique_ptr<ProjectNode> root_of(const Project& project, const std::filesystem::path& source_folder) {
    auto root = std::make_unique<ProjectNode>(NodeKind::Directory, std::string{}, std::string{}, nullptr);
    const auto& directories = project.directories();
    const auto top = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
    if (top != directories.end()) {
        auto& project_folder = add_directory(*root, project, static_cast<std::size_t>(top - directories.begin()),
                                             source_folder.filename().string());
        add_external_folder(project_folder, project);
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
