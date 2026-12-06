#include "model/project_tree_model.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QString>
#include <QVariant>

#include "cmake/block_condition.h"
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
            {Qt::ToolTipRole, tool_tip},
            {Qt::FontRole, [](const ProjectNode& node) { return node.changed ? QVariant{true} : QVariant{}; }},
            {ProjectTreeModel::EditableRole, [](const ProjectNode& node) { return QVariant{node.editable}; }}};
}

// Whether the project has a target of this name whose flag is set.
bool has_flag(const Project& project, const std::string& name, bool Target::* flag) {
    const auto target = project.find_target(name);
    return target && (*target).*flag;
}

// What the nodes of the tree are built from.
struct TreeSource {
    const Project& project;
    const ChangedTargets& changed;
    const ChangedDirectories& changed_directories;
};

// The label of a directory: its name, then its condition in brackets, if any.
std::string directory_label(const Directory& directory, std::string name) {
    if (!directory.condition) {
        return name;
    }
    return name + " [" + cmake::block_condition_text(*directory.condition) + "]";
}

// Adds one child per declared alias of the target of this node, bold when the target is.
void add_aliases(ProjectNode& target_node, const TreeSource& source) {
    const auto target = source.project.find_target(target_node.value);
    if (!target) {
        return;
    }
    for (const auto& alias : target->declared.aliases) {
        target_node.add(NodeKind::Alias, alias.value, target_node.value).changed = target_node.changed;
    }
}

void add_targets_sorted(ProjectNode& node, const TreeSource& source, std::vector<std::string> targets) {
    std::ranges::sort(targets);
    for (auto& target : targets) {
        auto& added = node.add(NodeKind::Target, target, target);
        added.conditional = has_flag(source.project, target, &Target::conditional);
        added.changed = source.changed.contains(target);
        added.editable = has_flag(source.project, target, &Target::editable) &&
                         !has_flag(source.project, target, &Target::external);
        add_aliases(added, source);
    }
}

// Adds the directory, then its subdirectories, then its targets sorted by name; external ones are left out.
ProjectNode& add_directory(ProjectNode& parent, const TreeSource& source, std::size_t directory_id,
                           std::string label) {
    const auto& project = source.project;
    const auto& directory = project.directories()[directory_id];
    auto& node = parent.add(NodeKind::Directory, directory_label(directory, std::move(label)), directory.source_path);
    node.editable = true;
    node.changed = source.changed_directories.contains(directory.source_path);
    for (const auto subdirectory : directory.subdirectories) {
        const auto& sub = project.directories()[subdirectory];
        if (!sub.external) {
            add_directory(node, source, subdirectory, std::filesystem::path{sub.source_path}.filename().string());
        }
    }
    auto targets = directory.targets;
    std::erase_if(targets, [&](const std::string& name) { return has_flag(project, name, &Target::external); });
    add_targets_sorted(node, source, std::move(targets));
    return node;
}

// Adds the folder "External dependencies" with the external targets sorted by name, if there is any.
void add_external_folder(ProjectNode& project_folder, const TreeSource& source) {
    const auto& project = source.project;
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
    add_targets_sorted(project_folder.add(NodeKind::Directory, label, std::string{}), source, std::move(names));
}

// The invisible root, whose only child is the project folder.
std::unique_ptr<ProjectNode> root_of(const TreeSource& source, const std::filesystem::path& source_folder) {
    const auto& project = source.project;
    auto root = std::make_unique<ProjectNode>(NodeKind::Directory, std::string{}, std::string{}, nullptr);
    const auto& directories = project.directories();
    const auto top = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
    if (top != directories.end()) {
        auto& project_folder = add_directory(*root, source, static_cast<std::size_t>(top - directories.begin()),
                                             source_folder.filename().string());
        add_external_folder(project_folder, source);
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

ProjectTreeModel::ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder,
                                   const ChangedTargets& changed, const ChangedDirectories& changed_directories)
    : TreeModel(root_of({.project = project, .changed = changed, .changed_directories = changed_directories},
                        source_folder),
                roles()) {}

NodeKind ProjectTreeModel::kind(const QModelIndex& index) const { return node(index).kind; }

std::string ProjectTreeModel::value(const QModelIndex& index) const { return node(index).value; }

QModelIndex ProjectTreeModel::find_target(const std::string& name) const {
    return find([&](const ProjectNode& node) { return node.kind == NodeKind::Target && node.value == name; });
}

std::string followed_target(const Project& before, const Project& after, const std::string& current) {
    if (after.find_target(current)) {
        return current;
    }
    const auto added = [](const Project& from, const Project& to) {
        std::vector<std::string> names;
        for (const auto& target : to.targets()) {
            if (!from.find_target(target.name)) {
                names.push_back(target.name);
            }
        }
        return names;
    };
    const auto removed = added(after, before);
    const auto created = added(before, after);
    const bool renamed = removed.size() == 1 && removed.front() == current && created.size() == 1;
    return renamed ? created.front() : std::string{};
}

std::optional<std::size_t> directory_index(const Project& project, std::string_view source_path) {
    const auto& directories = project.directories();
    const auto found = std::ranges::find_if(directories, [&](const Directory& directory) {
        return !directory.external && directory.source_path == source_path;
    });
    if (found == directories.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - directories.begin());
}

}  // namespace agentic_cmake::model
