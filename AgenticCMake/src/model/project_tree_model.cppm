export module agentic_cmake.model.project_tree_model;

import std;
import agentic_cmake.qt.core;

import agentic_cmake.model.project;
import agentic_cmake.model.tree_model;

export namespace agentic_cmake::model {

enum class NodeKind { Directory, Target };

// A node of the project tree: a directory or a target.
struct ProjectNode : NodeBase<ProjectNode> {
    ProjectNode(NodeKind node_kind, std::string node_label, std::string node_value, ProjectNode* parent_node)
        : kind(node_kind), label(std::move(node_label)), value(std::move(node_value)), owner(parent_node) {}

    std::vector<std::unique_ptr<ProjectNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<ProjectNode>>& children() const { return nodes; }
    ProjectNode* parent() const { return owner; }

    ProjectNode& add(NodeKind node_kind, std::string node_label, std::string node_value) {
        return *nodes.emplace_back(
            std::make_unique<ProjectNode>(node_kind, std::move(node_label), std::move(node_value), this));
    }

    NodeKind kind = NodeKind::Directory;
    std::string label;
    // The source path of a directory, or the name of a target.
    std::string value;
    ProjectNode* owner = nullptr;
    std::vector<std::unique_ptr<ProjectNode>> nodes;
};

// Read-only tree of the project: directories, then their targets sorted by name.
class ProjectTreeModel : public TreeModel<ProjectNode> {
public:
    static constexpr int ValueRole = Qt::UserRole + 1;

    ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder)
        : TreeModel(root_of(project, source_folder), roles()) {}

    [[nodiscard]] NodeKind kind(const QModelIndex& index) const { return node(index).kind; }
    [[nodiscard]] std::string value(const QModelIndex& index) const { return node(index).value; }

    // The index of the target node with this name, invalid when there is none.
    [[nodiscard]] QModelIndex find_target(const std::string& name) const {
        return find([&](const ProjectNode& node) { return node.kind == NodeKind::Target && node.value == name; });
    }

private:
    static Roles roles() {
        return {{Qt::DisplayRole, [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.label)}; }},
                {ValueRole, [](const ProjectNode& node) { return QVariant{QString::fromStdString(node.value)}; }}};
    }

    // The invisible root, whose only child is the project folder.
    static std::unique_ptr<ProjectNode> root_of(const Project& project, const std::filesystem::path& source_folder) {
        auto root = std::make_unique<ProjectNode>(NodeKind::Directory, std::string{}, std::string{}, nullptr);
        const auto& directories = project.directories();
        const auto top = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
        if (top != directories.end()) {
            add_directory(*root, project, static_cast<std::size_t>(top - directories.begin()),
                          source_folder.filename().string());
        }
        return root;
    }

    // Adds the directory, then its subdirectories, then its targets sorted by name.
    static void add_directory(ProjectNode& parent, const Project& project, std::size_t directory_id,
                              std::string label) {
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
};

}  // namespace agentic_cmake::model
