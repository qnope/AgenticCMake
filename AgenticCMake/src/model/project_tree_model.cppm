module;

#include <QAbstractItemModel>
#include <QString>
#include <QVariant>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

export module agentic_cmake.model.project_tree_model;

import agentic_cmake.model.project;
import agentic_cmake.model.tree_model;

export namespace agentic_cmake::model {

enum class NodeKind { Directory, Target };

// A node of the project tree: a directory or a target.
struct ProjectNode {
    NodeKind kind = NodeKind::Directory;
    std::string label;
    // The source path of a directory, or the name of a target.
    std::string value;
    std::optional<std::size_t> parent;
};

// Read-only tree of the project: directories, then their targets sorted by name.
class ProjectTreeModel : public TreeModel<ProjectNode> {
public:
    static constexpr int ValueRole = Qt::UserRole + 1;

    ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder)
        : TreeModel(nodes_of(project, source_folder), [](const ProjectNode& node) { return node.parent; },
                    roles()) {}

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

    static std::vector<ProjectNode> nodes_of(const Project& project, const std::filesystem::path& source_folder) {
        std::vector<ProjectNode> nodes;
        const auto& directories = project.directories();
        const auto root = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
        if (root != directories.end()) {
            add_directory(nodes, project, static_cast<std::size_t>(root - directories.begin()),
                          source_folder.filename().string(), std::nullopt);
        }
        return nodes;
    }

    // Adds the directory, then its subdirectories, then its targets sorted by name.
    static void add_directory(std::vector<ProjectNode>& nodes, const Project& project, std::size_t directory_id,
                              std::string label, std::optional<std::size_t> parent) {
        const auto& directory = project.directories()[directory_id];
        const auto position = nodes.size();
        nodes.push_back({NodeKind::Directory, std::move(label), directory.source_path, parent});
        for (const auto subdirectory : directory.subdirectories) {
            const auto& path = project.directories()[subdirectory].source_path;
            add_directory(nodes, project, subdirectory, std::filesystem::path{path}.filename().string(), position);
        }
        auto targets = directory.targets;
        std::ranges::sort(targets);
        for (auto& target : targets) {
            nodes.push_back({NodeKind::Target, target, target, position});
        }
    }
};

}  // namespace agentic_cmake::model
