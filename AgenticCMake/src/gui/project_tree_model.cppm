module;

#include <QAbstractItemModel>
#include <QApplication>
#include <QIcon>
#include <QStyle>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

export module agentic_cmake.gui.project_tree_model;

import agentic_cmake.model.project;

export namespace agentic_cmake::gui {

enum class NodeKind { Directory, Target };

// Read-only tree of the project: directories, then their targets sorted by name.
class ProjectTreeModel : public QAbstractItemModel {
public:
    // A node's value: the source path of a directory, or the name of a target.
    static constexpr int ValueRole = Qt::UserRole + 1;

    ProjectTreeModel() = default;
    ProjectTreeModel(const model::Project& project, const std::filesystem::path& source_folder) {
        const auto& directories = project.directories();
        const auto root = std::ranges::find_if(directories, [](const auto& directory) { return !directory.parent; });
        if (root != directories.end()) {
            add_directory(project, static_cast<std::size_t>(root - directories.begin()),
                          source_folder.filename().string(), std::nullopt);
        }
    }

    [[nodiscard]] NodeKind kind(const QModelIndex& index) const { return node(index).kind; }
    [[nodiscard]] std::string value(const QModelIndex& index) const { return node(index).value; }

    // The index of the target node with this name, invalid when there is none.
    [[nodiscard]] QModelIndex find_target(const std::string& name) const {
        for (std::size_t id = 0; id < nodes_.size(); ++id) {
            if (nodes_[id].kind == NodeKind::Target && nodes_[id].value == name) {
                return index_of(id);
            }
        }
        return {};
    }

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override {
        const auto& children = children_of(parent);
        if (column != 0 || row < 0 || row >= static_cast<int>(children.size())) {
            return {};
        }
        return createIndex(row, column, children[static_cast<std::size_t>(row)]);
    }

    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid()) {
            return {};
        }
        const auto parent = node(child).parent;
        return parent ? index_of(*parent) : QModelIndex{};
    }

    int rowCount(const QModelIndex& parent = {}) const override {
        return static_cast<int>(children_of(parent).size());
    }

    int columnCount(const QModelIndex& = {}) const override { return 1; }

    QVariant data(const QModelIndex& index, int role) const override {
        if (!index.isValid()) {
            return {};
        }
        const auto& current = node(index);
        switch (role) {
        case Qt::DisplayRole: return QString::fromStdString(current.label);
        case Qt::DecorationRole: return icon(current.kind);
        case ValueRole: return QString::fromStdString(current.value);
        default: return {};
        }
    }

private:
    struct Node {
        NodeKind kind = NodeKind::Directory;
        std::string label;
        std::string value;
        std::optional<std::size_t> parent;
        std::vector<std::size_t> children;
    };

    void add_directory(const model::Project& project, std::size_t directory_id, std::string label,
                       std::optional<std::size_t> parent) {
        const auto& directory = project.directories()[directory_id];
        const auto id = add_node({NodeKind::Directory, std::move(label), directory.source_path, parent, {}});
        for (const auto subdirectory : directory.subdirectories) {
            const auto& path = project.directories()[subdirectory].source_path;
            add_directory(project, subdirectory, std::filesystem::path{path}.filename().string(), id);
        }
        auto targets = directory.targets;
        std::ranges::sort(targets);
        for (const auto& target : targets) {
            add_node({NodeKind::Target, target, target, id, {}});
        }
    }

    std::size_t add_node(Node new_node) {
        const auto id = nodes_.size();
        const auto parent = new_node.parent;
        nodes_.push_back(std::move(new_node));
        (parent ? nodes_[*parent].children : roots_).push_back(id);
        return id;
    }

    [[nodiscard]] const Node& node(const QModelIndex& index) const { return nodes_[index.internalId()]; }

    [[nodiscard]] const std::vector<std::size_t>& children_of(const QModelIndex& parent) const {
        return parent.isValid() ? node(parent).children : roots_;
    }

    [[nodiscard]] QModelIndex index_of(std::size_t id) const {
        const auto& siblings = nodes_[id].parent ? nodes_[*nodes_[id].parent].children : roots_;
        const auto row = std::ranges::find(siblings, id) - siblings.begin();
        return createIndex(static_cast<int>(row), 0, id);
    }

    static QIcon icon(NodeKind kind) {
        return QApplication::style()->standardIcon(kind == NodeKind::Directory ? QStyle::SP_DirIcon
                                                                               : QStyle::SP_FileIcon);
    }

    std::vector<Node> nodes_;
    std::vector<std::size_t> roots_;
};

}  // namespace agentic_cmake::gui
