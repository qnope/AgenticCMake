#include "gui/preset_details_panel.h"

#include <utility>

#include <QAbstractItemView>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMetaObject>
#include <QStyleOptionViewItem>
#include <QTreeView>

#include <nlohmann/json.hpp>

#include "gui/condition_dialog.h"
#include "loader/presets_loader.h"

namespace agentic_cmake::gui {

namespace {

const std::vector<std::string> ConditionPath{"condition"};

}  // namespace

void replace_model(QAbstractItemView& view, QAbstractItemModel* model) {
    auto* own_selection = view.selectionModel();
    view.setModel(model);
    delete own_selection;
}

void PresetDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    VariableDelegate::initStyleOption(option, index);
    if (index.data(Qt::ForegroundRole).toBool()) {
        option->palette.setColor(QPalette::Text, option->palette.color(QPalette::Disabled, QPalette::Text));
    }
}

PresetDetailsPanel::PresetDetailsPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.details->setItemDelegate(new PresetDelegate(ui_.details));
    connect(ui_.details, &QTreeView::doubleClicked, this, [this](const QModelIndex& index) { open_condition(index); });
    clear();
}

PresetDetailsPanel::~PresetDetailsPanel() = default;

void PresetDetailsPanel::show_preset(const std::vector<model::PresetEntry>& entries, presets::PresetKind kind,
                                     std::string name) {
    kind_ = kind;
    name_ = std::move(name);
    auto model = std::make_unique<model::PresetDetailsModel>(
        entries, kind_, name_, std::string{loader::PresetsFileName},
        [this](const presets::FieldChange& change) { ask_later(change); });
    model->set_read_only(read_only_);
    replace_model(*ui_.details, model.get());
    model_ = std::move(model);
    ui_.details->expandAll();
    ui_.details->header()->resizeSections(QHeaderView::ResizeToContents);
    const auto file = model_->included_file();
    ui_.included_file->setText(tr("From %1, read-only").arg(file));
    ui_.included_file->setVisible(!file.isEmpty());
    ui_.pages->setCurrentWidget(ui_.details_page);
}

void PresetDetailsPanel::clear() {
    replace_model(*ui_.details, nullptr);
    model_.reset();
    ui_.included_file->setVisible(false);
    ui_.pages->setCurrentWidget(ui_.empty_page);
}

void PresetDetailsPanel::set_read_only(bool read_only) {
    read_only_ = read_only;
    if (model_) {
        model_->set_read_only(read_only);
        ui_.details->expandAll();
    }
}

void PresetDetailsPanel::on_field_change(FieldChangeRequest request) { request_ = std::move(request); }

// The change rewrites the file and the presets are shown again, which replaces the model: it is asked once the
// model has returned from setData().
void PresetDetailsPanel::ask_later(const presets::FieldChange& change) {
    QMetaObject::invokeMethod(
        this,
        [this, change] {
            if (request_) {
                request_(change);
            }
        },
        Qt::QueuedConnection);
}

// The dialog shows the condition, own or inherited; "OK" on its form asks the change only for an editable preset.
void PresetDetailsPanel::open_condition(const QModelIndex& index) {
    if (!model_ || !index.isValid()) {
        return;
    }
    const auto& row = model_->node(index);
    if (row.path != ConditionPath) {
        return;
    }
    ConditionDialog dialog(row.value.value_or(presets::Json(nullptr)), this);
    const bool editable = !read_only_ && model_->included_file().isEmpty();
    if (dialog.exec() != QDialog::Accepted || !dialog.editable() || !editable || !request_) {
        return;
    }
    request_({.kind = kind_, .preset = name_, .path = ConditionPath, .value = dialog.condition()});
}

}  // namespace agentic_cmake::gui
