#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/project_edits.h"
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
    // The category and the index in it of a declared value row; none for the other rows.
    std::optional<SettingCategory> category;
    std::size_t index = 0;
    CallLock lock = CallLock::None;
    // True for a declared value that the pending edits changed or added.
    bool changed = false;
    DetailsNode* owner = nullptr;
    std::vector<std::unique_ptr<DetailsNode>> nodes;
};

// Tree of the settings of one target: the sections Declared and Effective (only when cmake
// computed them), their non-empty categories, and the values with the columns Value and
// Visibility. An external target, or a name that is no target, gives no row.
// Qt::UserRole of a link row to a project target (or to an alias of one) is this target's name.
// Built on a project, it is read-only. Built on an edit session, it shows the pending project: the
// Value and Visibility cells of an unlocked declared value are editable (unless set read-only),
// and setData() pushes the edit on the command stack of the session; a locked value gives the
// reason of its lock as tooltip, and a value the pending edits changed is bold (Qt::FontRole holds
// true; the model has no Qt Gui).
class TargetDetailsModel : public TreeModel<DetailsNode> {
public:
    static constexpr int ValueColumn = 0;
    static constexpr int VisibilityColumn = 1;
    static constexpr int TargetRole = Qt::UserRole;
    // The visibilities that a Visibility cell accepts, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole + 1;

    // Alias name to the name of the aliased target.
    using Aliases = std::map<std::string, std::string, std::less<>>;

    TargetDetailsModel(const Project& project, std::string_view target_name, const Aliases& aliases = {},
                       QObject* parent = nullptr);
    // The session must outlive the model; the model follows each change of its pending project.
    TargetDetailsModel(EditSession& session, std::string_view target_name, QObject* parent = nullptr);

    void set_read_only(bool read_only);

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

private:
    // An edit of the value at an index of a category of a target.
    using ValueEdit =
        std::function<EditResult(const PendingProject&, std::string_view, SettingCategory, std::size_t)>;

    bool is_editable(const QModelIndex& index) const;
    // Pushes the edit named `text` of the declared value of `row`; false when it is refused.
    bool push_edit(const char* text, const DetailsNode& row, const ValueEdit& edit);
    // Updates the rows to the pending project of the session in place (see merge_rows).
    void refresh();

    EditSession* session_ = nullptr;
    std::string target_name_;
    bool read_only_ = false;
    // Lets the listener of the session know whether the model still lives.
    std::shared_ptr<TargetDetailsModel*> alive_;
};

}  // namespace agentic_cmake::model
