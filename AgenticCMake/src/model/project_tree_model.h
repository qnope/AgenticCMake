#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/tree_model.h"

namespace agentic_cmake::model {

enum class NodeKind { Directory, Target, Alias };

// A node of the project tree: a directory, a target, or an alias of its parent target.
struct ProjectNode : NodeBase<ProjectNode> {
    ProjectNode(NodeKind node_kind, std::string node_label, std::string node_value, ProjectNode* parent_node);

    std::vector<std::unique_ptr<ProjectNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<ProjectNode>>& children() const { return nodes; }
    ProjectNode* parent() const { return owner; }

    ProjectNode& add(NodeKind node_kind, std::string node_label, std::string node_value);

    NodeKind kind = NodeKind::Directory;
    std::string label;
    // The source path of a directory, the name of a target, or the name of the target of an alias.
    std::string value;
    // A target defined under a condition that the static reader cannot decide.
    bool conditional = false;
    // A target, or a directory whose condition, the pending edits changed.
    bool changed = false;
    // A directory of the project, or a target that the app may delete; not the external folder or its targets.
    bool editable = false;
    ProjectNode* owner = nullptr;
    std::vector<std::unique_ptr<ProjectNode>> nodes;
};

// The names of the targets that the pending edits changed.
using ChangedTargets = std::set<std::string, std::less<>>;

// The source paths of the directories whose condition the pending edits changed.
using ChangedDirectories = std::set<std::string, std::less<>>;

// Read-only tree of the project: directories, then their targets sorted by name, then a last folder
// "External dependencies" with the external targets sorted by name; external directories are not shown.
// A directory with a condition shows `<name> [<condition text>]`.
// Each target has one child per declared alias, in the order of its aliases, whose value is the target name.
// The changed targets, their aliases and the directories whose condition changed are bold: Qt::FontRole holds true
// (the model has no Qt Gui, the view makes the font bold).
class ProjectTreeModel : public TreeModel<ProjectNode> {
public:
    static constexpr int ValueRole = Qt::UserRole + 1;
    // True for a directory of the project, and for a target the app may delete.
    static constexpr int EditableRole = Qt::UserRole + 10;

    ProjectTreeModel(const Project& project, const std::filesystem::path& source_folder,
                     const ChangedTargets& changed = {}, const ChangedDirectories& changed_directories = {});

    [[nodiscard]] NodeKind kind(const QModelIndex& index) const;
    [[nodiscard]] std::string value(const QModelIndex& index) const;

    // The index of the target node with this name, invalid when there is none.
    [[nodiscard]] QModelIndex find_target(const std::string& name) const;
};

// The target the tree keeps current when the project changes from `before` to `after`: `current` while it is still
// there; else, when the change removed it and added exactly one target (a rename), that target; else none.
std::string followed_target(const Project& before, const Project& after, const std::string& current);

// The index in the project of the directory of the project at this source path, the value of its tree node.
std::optional<std::size_t> directory_index(const Project& project, std::string_view source_path);

}  // namespace agentic_cmake::model
