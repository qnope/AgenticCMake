#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <QWidget>

#include "cmake/cmake_cache.h"
#include "gui/cache_variable_dialog.h"
#include "gui/fwd_decls.h"
#include "gui/variable_delegate.h"
#include "model/preset_details_model.h"
#include "model/preset_details_rows.h"
#include "model/presets_list_model.h"
#include "presets/cache_variable_edit.h"
#include "ui_preset_details_panel.h"

namespace agentic_cmake::gui {

// Shows `model` in the view, and deletes the selection model the view made for the model it showed before.
void replace_model(QAbstractItemView& view, QAbstractItemModel* model);

// The delegate of the preset views: the delegate of the variables (a combo box for the choices, bold when
// Qt::FontRole holds true), with the text grey when Qt::ForegroundRole holds true (an inherited value, a
// hidden preset).
class PresetDelegate : public VariableDelegate {
public:
    using VariableDelegate::VariableDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

// The change of the cache variable `old_name` of the configure preset `preset` (an empty old name adds it) to
// the fields of the dialog; an empty type is no type.
presets::CacheVariableChange cache_variable_change(std::string preset, std::string old_name,
                                                   const CacheVariableFields& fields);

// The fields of the cache variable of `row`: its name, its type and the text of its value.
CacheVariableFields cache_variable_fields(const model::PresetDetailsNode& row);

// The form of the cache variable dialog opened by `action` on `row`, with the entries of the loaded cache: an
// empty form for "Add" or on the cacheVariables row, else the fields of the variable, its name editable only
// when it is an own one.
CacheVariableForm cache_variable_form(const model::PresetDetailsNode& row, std::vector<cmake::CacheEntry> cache,
                                      model::CacheVariableAction action = model::CacheVariableAction::Edit);

// The panel of the details of the selected preset, or "No preset selected". An edit of a value, or "OK" in the
// condition dialog opened by a double click on the condition row, asks the field change to the callback.
// A preset of an included file shows its file, and none of its rows is editable.
// The cache variables of a configure preset are edited through a context menu ("Add…", "Edit…", "Remove") and a
// double click on a variable, which open the cache variable dialog; "OK" asks the change, and the dialog stays
// open when it is refused. "Remove" asks the removal without confirmation.
class PresetDetailsPanel : public QWidget {
public:
    using FieldChangeRequest = model::PresetDetailsModel::FieldChangeRequest;
    // Whether the change was made.
    using CacheVariableRequest = std::function<bool(const presets::CacheVariableChange& change)>;
    using CacheVariableRemoval = std::function<void(const std::string& preset, const std::string& name)>;

    explicit PresetDetailsPanel(QWidget* parent = nullptr);
    ~PresetDetailsPanel() override;

    // Shows the details of the preset `name` of `kind`, among the presets of the project.
    void show_preset(const std::vector<model::PresetEntry>& entries, presets::PresetKind kind, std::string name);
    // Shows "No preset selected".
    void clear();
    // Read-only: no row is editable.
    void set_read_only(bool read_only);
    void on_field_change(FieldChangeRequest request);
    void on_cache_variable_change(CacheVariableRequest request);
    void on_cache_variable_remove(CacheVariableRemoval removal);
    // The entries of the loaded project's cache, which the cache variable dialog suggests.
    void set_cache(std::vector<cmake::CacheEntry> cache);

private:
    void open_double_clicked(const QModelIndex& index);
    void open_condition(const QModelIndex& index);
    void show_cache_variable_menu(const QPoint& position);
    void run_cache_variable_action(model::CacheVariableAction action, const model::PresetDetailsNode& row);
    void open_cache_variable_dialog(CacheVariableForm form, std::string old_name);
    void ask_later(const presets::FieldChange& change);

    Ui::PresetDetailsPanel ui_;
    std::unique_ptr<model::PresetDetailsModel> model_;
    presets::PresetKind kind_{};
    std::string name_;
    bool read_only_ = false;
    FieldChangeRequest request_;
    CacheVariableRequest cache_variable_request_;
    CacheVariableRemoval cache_variable_removal_;
    std::vector<cmake::CacheEntry> cache_;
};

}  // namespace agentic_cmake::gui
