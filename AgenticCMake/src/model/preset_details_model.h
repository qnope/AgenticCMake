#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QStringList>

#include "model/fwd_decls.h"
#include "model/preset_details_rows.h"
#include "model/presets_list_model.h"
#include "model/tree_model.h"
#include "presets/preset_edits.h"

namespace agentic_cmake::model {

// The details of one preset, with the columns Field, Value and Type: the rows of preset_details_rows(); the
// Type column shows the type of a cache variable and is empty on the other rows.
// An inherited value is grey (Qt::ForegroundRole holds true on all its cells: the model has no Qt Gui, the
// view greys it) and its tooltip names the preset it comes from. hidden, cleanFirst and
// output.outputOnFailure are checkboxes (Qt::CheckStateRole); the lists are text separated by ';'; the
// Value cell of configurePreset gives the configure presets as choices (ChoicesRole). The Value cell of inherits
// gives the items of its combo box (InheritsItemsRole) and the current parents (ParentsRole), and is set with
// the new parents as a QStringList.
// Setting a Value cell (Qt::EditRole, or Qt::CheckStateRole for a checkbox) changes nothing in the model:
// it asks the field change to the request function, which writes the file; an empty text removes the own
// value, so an inherited one shows again. name, condition, the sections, the cache variables and the workflow
// steps are not editable here: the cache variables are edited through the actions of cache_variable_menu().
// A preset of an included file, or a model set read-only, has no editable or checkable cell.
class PresetDetailsModel : public TreeModel<PresetDetailsNode> {
public:
    static constexpr int FieldColumn = 0;
    static constexpr int ValueColumn = 1;
    static constexpr int TypeColumn = 2;
    // The names of the configure presets, as a QStringList.
    static constexpr int ChoicesRole = Qt::UserRole;
    // The items of the inherits combo box, as a std::vector<InheritsItem>.
    static constexpr int InheritsItemsRole = Qt::UserRole + 1;
    // The parents of the preset, as a QStringList.
    static constexpr int ParentsRole = Qt::UserRole + 2;

    using FieldChangeRequest = std::function<void(const presets::FieldChange&)>;

    // `entries` are the presets of the project, `main_file` the path of its CMakePresets.json.
    PresetDetailsModel(const std::vector<PresetEntry>& entries, presets::PresetKind kind, std::string name,
                       const std::filesystem::path& main_file, FieldChangeRequest request,
                       QObject* parent = nullptr);

    void set_read_only(bool read_only);

    // The path of the file of a preset from an included file, empty for a preset of CMakePresets.json.
    [[nodiscard]] QString included_file() const;

    // The context menu of the row at `index`, as model::cache_variable_menu() gives it for this preset.
    [[nodiscard]] std::vector<CacheVariableMenuItem> cache_variable_menu(const QModelIndex& index) const;

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

private:
    [[nodiscard]] bool is_editable(const QModelIndex& index) const;
    [[nodiscard]] QVariant value_data(const PresetDetailsNode& row, int role) const;
    // Asks the change of the field of `row` to `value` (none removes it), unless it is its own value already.
    void ask_change(const PresetDetailsNode& row, std::optional<presets::Json> value) const;
    // Asks the change of `inherits` to `parents`, unless they are the parents already.
    void ask_parents_change(const PresetDetailsNode& row, const QStringList& parents) const;

    presets::PresetKind kind_;
    std::string name_;
    QStringList configure_presets_;
    std::vector<std::string> offered_parents_;
    QString included_file_;
    FieldChangeRequest request_;
    bool read_only_ = false;
};

}  // namespace agentic_cmake::model
