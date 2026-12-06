#pragma once

#include "gui/fwd_decls.h"
#include "gui/preset_details_panel.h"

namespace agentic_cmake::gui {

// The delegate of the preset details: the preset delegate, with a combo box of checkable presets on the
// inherits row (PresetDetailsModel::InheritsItemsRole). A click on an item checks or unchecks it and keeps the
// list open; the closed combo box sets the new parents, as a QStringList, on the row.
class InheritsDelegate : public PresetDelegate {
public:
    using PresetDelegate::PresetDelegate;

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
};

}  // namespace agentic_cmake::gui
