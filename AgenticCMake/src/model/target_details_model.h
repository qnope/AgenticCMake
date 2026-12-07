#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/pending_project.h"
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
    // The settings member that holds a declared value row (precompile_reuse for the "Reuse from" row); none for
    // the other rows.
    std::vector<SettingValue> TargetSettings::* member = nullptr;
    CallLock lock = CallLock::None;
    // True for a declared value that the pending edits changed or added.
    bool changed = false;
    // The text of the Condition column of a declared value (its chain branch and configuration term).
    std::string condition;
    DetailsNode* owner = nullptr;
    std::vector<std::unique_ptr<DetailsNode>> nodes;
};

// Tree of the settings of one target: the sections Declared and Effective (only when cmake
// computed them), their non-empty categories, and the values with the columns Value, Visibility and
// Condition (the real condition of a declared value, empty for the other rows; an alias has an empty
// Visibility cell, never editable). An external target, or a name that is no target, gives no row.
// The sources are split into Sources, Forms (`.ui`) and Resources (`.qrc`, then the files of
// qt_add_resources); a form or resource source row is edited as the source it is, a qt_add_resources
// file is not editable. The Precompiled headers follow Compile options: the headers, then the row
// "Reuse from <target>" of a reuse, not editable, with no visibility.
// Qt::UserRole of a link row to a project target (or to an alias of one) is this target's name.
// Built on a project, it is read-only. Built on a pending project, it shows it: the Value and
// Visibility cells of an unlocked declared value are editable (unless set read-only), their Qt::EditRole is their
// text, and setData()
// changes no row: it gives the edit and its text to the edit function, and the model shows the next
// pending project it is given, in place. A locked value gives the reason of its lock as tooltip, and
// a value the pending edits changed is bold (Qt::FontRole holds true; the model has no Qt Gui).
// The Condition cell is never edited in place: its ConditionEditableRole tells whether the condition
// of the value can be changed (an unlocked declared value of an editable target, not read-only).
class TargetDetailsModel : public TreeModel<DetailsNode> {
public:
    static constexpr int ValueColumn = 0;
    static constexpr int VisibilityColumn = 1;
    static constexpr int ConditionColumn = 2;
    static constexpr int TargetRole = Qt::UserRole;
    // The visibilities that a Visibility cell accepts, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole + 1;
    // In the Condition column: true when the condition of the value can be changed.
    static constexpr int ConditionEditableRole = Qt::UserRole;

    // Alias name to the name of the aliased target.
    using Aliases = std::map<std::string, std::string, std::less<>>;
    // Asks for the edit named `text` (translated) of a declared value; false when it is refused.
    using EditFunction = std::function<bool(const std::string& text, const ValueEdit& edit)>;

    TargetDetailsModel(const Project& project, std::string_view target_name, const Aliases& aliases = {},
                       QObject* parent = nullptr);
    // `loaded` is the project before the pending edits, whose values are not bold.
    TargetDetailsModel(const PendingProject& pending, const Project& loaded, std::string_view target_name,
                       EditFunction edit, QObject* parent = nullptr);

    // Updates the rows to the new pending project in place: the rows that stay keep their indexes.
    void set_pending(const PendingProject& pending, const Project& loaded);
    void set_read_only(bool read_only);

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

private:
    // True for an unlocked declared value of an editable session, not read-only.
    bool is_editable_value(const QModelIndex& index) const;
    // True for a Value or Visibility cell of an editable value.
    bool is_editable(const QModelIndex& index) const;
    bool is_condition_editable(const QModelIndex& index) const;
    // Gives the edit named `text` of the declared value of `row` to the edit function.
    bool forward_edit(const char* text, const DetailsNode& row, std::variant<std::string, Visibility> change);

    EditFunction edit_;
    std::string target_name_;
    bool interface_library_ = false;
    bool editable_target_ = false;
    bool read_only_ = false;
};

}  // namespace agentic_cmake::model
