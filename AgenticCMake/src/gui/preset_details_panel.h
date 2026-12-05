#pragma once

#include <memory>
#include <string>
#include <vector>

#include <QWidget>

#include "gui/fwd_decls.h"
#include "gui/variable_delegate.h"
#include "model/preset_details_model.h"
#include "model/presets_list_model.h"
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

// The panel of the details of the selected preset, or "No preset selected". An edit of a value, or "OK" in the
// condition dialog opened by a double click on the condition row, asks the field change to the callback.
// A preset of an included file shows its file, and none of its rows is editable.
class PresetDetailsPanel : public QWidget {
public:
    using FieldChangeRequest = model::PresetDetailsModel::FieldChangeRequest;

    explicit PresetDetailsPanel(QWidget* parent = nullptr);
    ~PresetDetailsPanel() override;

    // Shows the details of the preset `name` of `kind`, among the presets of the project.
    void show_preset(const std::vector<model::PresetEntry>& entries, presets::PresetKind kind, std::string name);
    // Shows "No preset selected".
    void clear();
    // Read-only: no row is editable.
    void set_read_only(bool read_only);
    void on_field_change(FieldChangeRequest request);

private:
    void open_condition(const QModelIndex& index);
    void ask_later(const presets::FieldChange& change);

    Ui::PresetDetailsPanel ui_;
    std::unique_ptr<model::PresetDetailsModel> model_;
    presets::PresetKind kind_{};
    std::string name_;
    bool read_only_ = false;
    FieldChangeRequest request_;
};

}  // namespace agentic_cmake::gui
