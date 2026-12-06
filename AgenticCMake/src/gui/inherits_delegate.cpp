#include "gui/inherits_delegate.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QComboBox>
#include <QEvent>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QStandardItemModel>
#include <QStringList>

#include "model/inherits_choices.h"
#include "model/preset_details_model.h"

namespace agentic_cmake::gui {

namespace {

using model::PresetDetailsModel;

std::vector<model::InheritsItem> items_of(const QModelIndex& index) {
    return index.data(PresetDetailsModel::InheritsItemsRole).value<std::vector<model::InheritsItem>>();
}

bool has_items(const QModelIndex& index) { return index.data(PresetDetailsModel::InheritsItemsRole).isValid(); }

// The combo box of the inherits row: one checkable item per offered preset. A click (or Space) on an item
// changes the parents and keeps the list open; `on_closed` runs when the list closes the first time.
class InheritsCombo : public QComboBox {
public:
    using Closed = std::function<void(InheritsCombo* combo)>;

    InheritsCombo(QWidget* parent, Closed on_closed)
        : QComboBox(parent), items_(new QStandardItemModel(this)), on_closed_(std::move(on_closed)) {
        setModel(items_);
        view()->viewport()->installEventFilter(this);
        view()->installEventFilter(this);
    }

    void show_parents(const std::vector<model::InheritsItem>& items, std::vector<std::string> parents) {
        items_->clear();
        for (const auto& item : items) {
            auto* row = new QStandardItem(QString::fromStdString(item.name));
            row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            items_->appendRow(row);
        }
        parents_ = std::move(parents);
        show_checks();
    }

    [[nodiscard]] QStringList parents() const {
        QStringList names;
        for (const auto& parent : parents_) {
            names.append(QString::fromStdString(parent));
        }
        return names;
    }

    void hidePopup() override {
        QComboBox::hidePopup();
        if (!closed_) {  // commits once, the editor closes after
            closed_ = true;
            on_closed_(this);
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::MouseButtonRelease && watched == view()->viewport()) {
            click(view()->indexAt(static_cast<QMouseEvent*>(event)->position().toPoint()));
            return true;
        }
        if (event->type() == QEvent::KeyPress && watched == view() &&
            static_cast<QKeyEvent*>(event)->key() == Qt::Key_Space) {
            click(view()->currentIndex());
            return true;
        }
        return QComboBox::eventFilter(watched, event);
    }

private:
    void click(const QModelIndex& index) {
        if (index.isValid()) {
            parents_ = model::clicked_parents(std::move(parents_), index.data().toString().toStdString());
            show_checks();
        }
    }

    void show_checks() {
        for (int row = 0; row < items_->rowCount(); ++row) {
            auto* item = items_->item(row);
            const bool checked = std::ranges::contains(parents_, item->text().toStdString());
            item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
        }
        setCurrentIndex(-1);
        setPlaceholderText(parents().join(QStringLiteral("; ")));
    }

    QStandardItemModel* items_;
    Closed on_closed_;
    bool closed_ = false;
    std::vector<std::string> parents_;
};

}  // namespace

QWidget* InheritsDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                        const QModelIndex& index) const {
    if (!has_items(index)) {
        return PresetDelegate::createEditor(parent, option, index);
    }
    // The list closed commits the parents; the list opens with the editor.
    auto* combo = new InheritsCombo(parent, [this](InheritsCombo* closed) {
        auto* self = const_cast<InheritsDelegate*>(this);
        emit self->commitData(closed);
        emit self->closeEditor(closed);
    });
    QMetaObject::invokeMethod(combo, &QComboBox::showPopup, Qt::QueuedConnection);
    return combo;
}

void InheritsDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    auto* combo = dynamic_cast<InheritsCombo*>(editor);
    if (combo == nullptr) {
        PresetDelegate::setEditorData(editor, index);
        return;
    }
    std::vector<std::string> parents;
    for (const auto& parent : index.data(PresetDetailsModel::ParentsRole).toStringList()) {
        parents.push_back(parent.toStdString());
    }
    combo->show_parents(items_of(index), std::move(parents));
}

void InheritsDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    auto* combo = dynamic_cast<InheritsCombo*>(editor);
    if (combo == nullptr) {
        PresetDelegate::setModelData(editor, model, index);
        return;
    }
    model->setData(index, combo->parents(), Qt::EditRole);
}

}  // namespace agentic_cmake::gui
