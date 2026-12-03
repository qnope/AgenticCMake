#include "gui/variable_delegate.h"

#include <cstddef>
#include <string>
#include <vector>

#include <QComboBox>
#include <QStandardItemModel>
#include <QStringList>

#include "gui/choice_list.h"
#include "model/variables_model.h"

namespace agentic_cmake::gui {

namespace {

std::vector<std::string> choices(const QModelIndex& index) {
    std::vector<std::string> strings;
    for (const auto& string : index.data(model::VariablesModel::ChoicesRole).toStringList()) {
        strings.push_back(string.toStdString());
    }
    return strings;
}

Qt::CheckState check_state(bool checked) { return checked ? Qt::Checked : Qt::Unchecked; }

void show_items(QStandardItemModel& items, const std::vector<ChoiceItem>& choice_items) {
    items.clear();
    for (const auto& choice : choice_items) {
        auto* item = new QStandardItem(QString::fromStdString(choice.text));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(check_state(choice.checked));
        items.appendRow(item);
    }
}

std::vector<ChoiceItem> shown_items(const QStandardItemModel& items) {
    std::vector<ChoiceItem> choice_items;
    for (int row = 0; row < items.rowCount(); ++row) {
        const auto* item = items.item(row);
        choice_items.push_back({.text = item->text().toStdString(), .checked = item->checkState() == Qt::Checked});
    }
    return choice_items;
}

void check_only(QStandardItemModel& items, const std::vector<ChoiceItem>& choice_items) {
    for (int row = 0; row < items.rowCount(); ++row) {
        items.item(row)->setCheckState(check_state(choice_items[static_cast<std::size_t>(row)].checked));
    }
}

int checked_row(const QStandardItemModel& items) {
    for (int row = 0; row < items.rowCount(); ++row) {
        if (items.item(row)->checkState() == Qt::Checked) {
            return row;
        }
    }
    return -1;
}

}  // namespace

EditorKind editor_kind(const QModelIndex& index) {
    if (!index.flags().testFlag(Qt::ItemIsEditable)) {
        return EditorKind::None;
    }
    return index.data(model::VariablesModel::ChoicesRole).toStringList().isEmpty() ? EditorKind::Text
                                                                                   : EditorKind::Choices;
}

QWidget* VariableDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                        const QModelIndex& index) const {
    switch (editor_kind(index)) {
    case EditorKind::Choices:
        return create_choices_editor(parent, index);
    case EditorKind::Text:
        return QStyledItemDelegate::createEditor(parent, option, index);
    case EditorKind::None:
        break;
    }
    return nullptr;
}

void VariableDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    auto* combo = qobject_cast<QComboBox*>(editor);
    if (combo == nullptr) {
        QStyledItemDelegate::setEditorData(editor, index);
        return;
    }
    auto& items = static_cast<QStandardItemModel&>(*combo->model());
    show_items(items, choice_items(choices(index), index.data(Qt::EditRole).toString().toStdString()));
    combo->setCurrentIndex(checked_row(items));
}

void VariableDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    auto* combo = qobject_cast<QComboBox*>(editor);
    if (combo == nullptr) {
        QStyledItemDelegate::setModelData(editor, model, index);
        return;
    }
    model->setData(index, combo->currentText(), Qt::EditRole);
}

void VariableDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    option->font.setBold(index.data(Qt::FontRole).toBool());
}

// A click on an item checks only it and commits its text as the value.
QComboBox* VariableDelegate::create_choices_editor(QWidget* parent, const QModelIndex& index) const {
    auto* combo = new QComboBox(parent);
    auto* items = new QStandardItemModel(combo);
    combo->setModel(items);
    combo->setItemDelegate(new QStyledItemDelegate(combo));  // draws the check boxes of the items
    combo->setToolTip(index.data(Qt::ToolTipRole).toString());
    connect(combo, &QComboBox::activated, combo, [this, combo, items](int row) {
        const auto list = click_choice(shown_items(*items), static_cast<std::size_t>(row));
        check_only(*items, list.items);
        combo->setCurrentText(QString::fromStdString(list.value));
        auto* self = const_cast<VariableDelegate*>(this);
        emit self->commitData(combo);
        emit self->closeEditor(combo);
    });
    return combo;
}

}  // namespace agentic_cmake::gui
