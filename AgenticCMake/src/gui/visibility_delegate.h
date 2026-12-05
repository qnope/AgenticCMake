#pragma once

#include <QSize>
#include <QString>
#include <QStyledItemDelegate>

#include "gui/fwd_decls.h"
#include "gui/variable_delegate.h"

#include <functional>

namespace agentic_cmake::gui {

// The editor of a cell of a TargetDetailsModel: none for a cell that is not editable, a combo box of the
// visibilities a Visibility cell accepts, a line edit for a Value cell.
EditorKind details_editor_kind(const QModelIndex& index);

// How wide a text is in the font of a cell, and how high a line is.
struct TextMetrics {
    std::function<int(const QString&)> width;
    int height = 0;
};

// The size hint of a cell of a TargetDetailsModel whose own size is cell: a Visibility cell with a combo box is
// widened to hold the combo box, arrow included, showing the longest of its choices whole.
QSize details_size_hint(const QSize& cell, const QStyle& style, const TextMetrics& metrics, const QModelIndex& index);

// The item delegate of the details of the Target panel: a combo box for the visibility, a line edit for the value;
// the changed values are bold.
class VisibilityDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

}  // namespace agentic_cmake::gui
