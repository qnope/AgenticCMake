#include "gui/visibility_delegate.h"

#include <QApplication>
#include <QComboBox>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QStringList>

#include "model/target_details_model.h"

namespace agentic_cmake::gui {

namespace {

QStringList choices(const QModelIndex& index) {
    return index.data(model::TargetDetailsModel::ChoicesRole).toStringList();
}

// The size of a combo box showing the widest of the choices, as the style draws it.
QSize combo_size(const QStyle& style, const TextMetrics& metrics, const QStringList& choices) {
    int text_width = 0;
    for (const auto& choice : choices) {
        text_width = std::max(text_width, metrics.width(choice));
    }
    const QStyleOptionComboBox combo;
    return style.sizeFromContents(QStyle::CT_ComboBox, &combo, QSize{text_width, metrics.height}, nullptr);
}

}  // namespace

EditorKind details_editor_kind(const QModelIndex& index) {
    if (!index.isValid() || !index.flags().testFlag(Qt::ItemIsEditable)) {
        return EditorKind::None;
    }
    return index.column() == model::TargetDetailsModel::VisibilityColumn ? EditorKind::Choices : EditorKind::Text;
}

QSize details_size_hint(const QSize& cell, const QStyle& style, const TextMetrics& metrics, const QModelIndex& index) {
    if (details_editor_kind(index) != EditorKind::Choices) {
        return cell;
    }
    return cell.expandedTo(combo_size(style, metrics, choices(index)));
}

// A choice picked in the combo box is committed at once.
QWidget* VisibilityDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                          const QModelIndex& index) const {
    switch (details_editor_kind(index)) {
    case EditorKind::Choices: {
        auto* combo = new QComboBox(parent);
        combo->addItems(choices(index));
        connect(combo, &QComboBox::activated, combo, [this, combo] {
            auto* self = const_cast<VisibilityDelegate*>(this);
            emit self->commitData(combo);
            emit self->closeEditor(combo);
        });
        return combo;
    }
    case EditorKind::Text:
        return QStyledItemDelegate::createEditor(parent, option, index);
    case EditorKind::None:
        break;
    }
    return nullptr;
}

void VisibilityDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    if (auto* combo = qobject_cast<QComboBox*>(editor)) {
        combo->setCurrentIndex(combo->findText(index.data().toString()));
        return;
    }
    QStyledItemDelegate::setEditorData(editor, index);
}

void VisibilityDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    if (auto* combo = qobject_cast<QComboBox*>(editor)) {
        model->setData(index, combo->currentText(), Qt::EditRole);
        return;
    }
    QStyledItemDelegate::setModelData(editor, model, index);
}

QSize VisibilityDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const auto* style = option.widget != nullptr ? option.widget->style() : QApplication::style();
    const auto& font = option.fontMetrics;
    const TextMetrics metrics{.width = [&font](const QString& text) { return font.horizontalAdvance(text); },
                              .height = font.height()};
    return details_size_hint(QStyledItemDelegate::sizeHint(option, index), *style, metrics, index);
}

void VisibilityDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    option->font.setBold(index.data(Qt::FontRole).toBool());
}

}  // namespace agentic_cmake::gui
