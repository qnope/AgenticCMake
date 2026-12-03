#pragma once

#include <QStyledItemDelegate>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// The editor of a cell: none (a BOOL value toggles its check state in place, the other cells are
// read-only), a line edit, or a combo box of the strings of the entry.
enum class EditorKind { None, Text, Choices };

// The editor of a cell of a VariablesModel.
EditorKind editor_kind(const QModelIndex& index);

// The item delegate of the variables table: a combo box with one checkable item per string for an
// entry with strings, a line edit for another entry; the rows of changed entries are bold.
class VariableDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

private:
    QComboBox* create_choices_editor(QWidget* parent, const QModelIndex& index) const;
};

}  // namespace agentic_cmake::gui
