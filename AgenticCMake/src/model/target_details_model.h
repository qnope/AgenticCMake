#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/target_settings.h"
#include "model/tree_model.h"

namespace agentic_cmake::model {

// A row of the target details: a section (Declared, Effective), a category, or a value.
struct DetailsNode : NodeBase<DetailsNode> {
    DetailsNode(std::string node_text, Visibility node_visibility, std::string node_target, DetailsNode* parent_node);

    std::vector<std::unique_ptr<DetailsNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<DetailsNode>>& children() const { return nodes; }
    DetailsNode* parent() const { return owner; }

    DetailsNode& add(std::string node_text, Visibility node_visibility = Visibility::None,
                     std::string node_target = {});

    std::string text;
    Visibility visibility = Visibility::None;
    // The project target that a link row names; empty for the other rows.
    std::string target;
    DetailsNode* owner = nullptr;
    std::vector<std::unique_ptr<DetailsNode>> nodes;
};

// Read-only tree of the settings of one target: the sections Declared and Effective (only when
// cmake computed them), their non-empty categories, and the values with the columns Value and
// Visibility. An external target, or a name that is no target, gives no row.
// Qt::UserRole of a link row to a project target (or to an alias of one) is this target's name.
class TargetDetailsModel : public TreeModel<DetailsNode> {
public:
    static constexpr int ValueColumn = 0;
    static constexpr int VisibilityColumn = 1;
    static constexpr int TargetRole = Qt::UserRole;

    // Alias name to the name of the aliased target.
    using Aliases = std::map<std::string, std::string, std::less<>>;

    TargetDetailsModel(const Project& project, std::string_view target_name, const Aliases& aliases = {},
                       QObject* parent = nullptr);

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
};

}  // namespace agentic_cmake::model
