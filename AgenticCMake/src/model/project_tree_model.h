#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/tree_model.h"

namespace agentic_cmake::model {

enum class NodeKind { Directory, Target };

// A node of the project tree: a directory or a target.
struct ProjectNode : NodeBase<ProjectNode> {
    ProjectNode(NodeKind node_kind, std::string node_label, std::string node_value, ProjectNode* parent_node);

    std::vector<std::unique_ptr<ProjectNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<ProjectNode>>& children() const { return nodes; }
    ProjectNode* parent() const { return owner; }

    ProjectNode& add(NodeKind node_kind, std::string node_label, std::string node_value);

    NodeKind kind = NodeKind::Directory;
    std::string label;
    // The source path of a directory, or the name of a target.
    std::string value;
    // A target defined under a condition that the static reader cannot decide.
    bool conditional = false;
    ProjectNode* owner = nullptr;
    std::vector<std::unique_ptr<ProjectNode>> nodes;
};

// Read-only tree of the project: directories, then their targets sorted by name, then a last folder
// "External dependencies" with the external targets sorted by name; external directories are not shown.
class ProjectTreeModel : public TreeModel<ProjectNode> {
public:
    static constexpr int ValueRole = Qt::UserRole + 1;

    ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder);

    [[nodiscard]] NodeKind kind(const QModelIndex& index) const;
    [[nodiscard]] std::string value(const QModelIndex& index) const;

    // The index of the target node with this name, invalid when there is none.
    [[nodiscard]] QModelIndex find_target(const std::string& name) const;
};

}  // namespace agentic_cmake::model
