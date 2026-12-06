#include "gui/preset_details_panel.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

#include <QAbstractItemView>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QMetaObject>
#include <QStyleOptionViewItem>
#include <QTreeView>

#include <nlohmann/json.hpp>

#include "gui/condition_dialog.h"
#include "gui/inherits_delegate.h"
#include "loader/presets_loader.h"

namespace agentic_cmake::gui {

namespace {

const std::vector<std::string> ConditionPath{"condition"};

// The cache variable dialog that closes on "OK" only when `submit` makes the change.
class SubmittingCacheVariableDialog : public CacheVariableDialog {
public:
    using Submit = std::function<bool(const CacheVariableFields& fields)>;

    SubmittingCacheVariableDialog(CacheVariableForm form, Submit submit, QWidget* parent)
        : CacheVariableDialog(std::move(form), parent), submit_(std::move(submit)) {}

    void accept() override {
        if (submit_(fields())) {
            QDialog::accept();
        }
    }

private:
    Submit submit_;
};

QString action_text(model::CacheVariableAction action) {
    switch (action) {
    case model::CacheVariableAction::Add:
        return PresetDetailsPanel::tr("Add…");
    case model::CacheVariableAction::Edit:
        return PresetDetailsPanel::tr("Edit…");
    case model::CacheVariableAction::Remove:
        return PresetDetailsPanel::tr("Remove");
    }
    return {};
}

}  // namespace

presets::CacheVariableChange cache_variable_change(std::string preset, std::string old_name,
                                                   const CacheVariableFields& fields) {
    return {.preset = std::move(preset),
            .old_name = std::move(old_name),
            .variable = {.name = fields.name,
                         .type = fields.type.empty() ? std::nullopt : std::optional{fields.type},
                         .value = fields.value}};
}

CacheVariableFields cache_variable_fields(const model::PresetDetailsNode& row) {
    return {.name = row.label, .type = row.type, .value = row.value ? model::cache_value_text(*row.value) : ""};
}

CacheVariableForm cache_variable_form(const model::PresetDetailsNode& row, std::vector<cmake::CacheEntry> cache,
                                      model::CacheVariableAction action) {
    if (action == model::CacheVariableAction::Add || row.kind != model::DetailRow::CacheVariable) {
        return CacheVariableForm::add(std::move(cache));
    }
    return CacheVariableForm::edit(cache_variable_fields(row), !row.inherited, std::move(cache));
}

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
    ui_.details->setItemDelegate(new InheritsDelegate(ui_.details));
    connect(ui_.details, &QTreeView::doubleClicked, this,
            [this](const QModelIndex& index) { open_double_clicked(index); });
    ui_.details->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui_.details, &QTreeView::customContextMenuRequested, this,
            [this](const QPoint& position) { show_cache_variable_menu(position); });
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

void PresetDetailsPanel::on_cache_variable_change(CacheVariableRequest request) {
    cache_variable_request_ = std::move(request);
}

void PresetDetailsPanel::on_cache_variable_remove(CacheVariableRemoval removal) {
    cache_variable_removal_ = std::move(removal);
}

void PresetDetailsPanel::set_cache(std::vector<cmake::CacheEntry> cache) { cache_ = std::move(cache); }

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

// A cache variable that can be edited opens its dialog, the condition row the condition dialog.
void PresetDetailsPanel::open_double_clicked(const QModelIndex& index) {
    if (!model_ || !index.isValid()) {
        return;
    }
    const auto& row = model_->node(index);
    if (row.kind != model::DetailRow::CacheVariable) {
        open_condition(index);
    } else if (std::ranges::contains(model_->cache_variable_menu(index),
                                     model::CacheVariableMenuItem{model::CacheVariableAction::Edit})) {
        run_cache_variable_action(model::CacheVariableAction::Edit, row);
    }
}

void PresetDetailsPanel::show_cache_variable_menu(const QPoint& position) {
    const auto index = ui_.details->indexAt(position);
    const auto items = model_ ? model_->cache_variable_menu(index) : std::vector<model::CacheVariableMenuItem>{};
    if (items.empty()) {
        return;
    }
    QMenu menu(this);
    std::vector<std::pair<QAction*, model::CacheVariableAction>> actions;
    for (const auto& item : items) {
        auto* action = menu.addAction(action_text(item.action));
        action->setEnabled(item.enabled);
        actions.emplace_back(action, item.action);
    }
    const auto* chosen = menu.exec(ui_.details->viewport()->mapToGlobal(position));
    const auto found = std::ranges::find(actions, chosen, &std::pair<QAction*, model::CacheVariableAction>::first);
    if (found != actions.end()) {
        run_cache_variable_action(found->second, model_->node(index));
    }
}

void PresetDetailsPanel::run_cache_variable_action(model::CacheVariableAction action,
                                                   const model::PresetDetailsNode& row) {
    if (action == model::CacheVariableAction::Remove) {
        // A copy: the removal shows the preset again, which replaces the row.
        const auto name = row.label;
        if (cache_variable_removal_) {
            cache_variable_removal_(name_, name);
        }
        return;
    }
    const bool edit = action == model::CacheVariableAction::Edit;
    open_cache_variable_dialog(cache_variable_form(row, cache_, action), edit ? row.label : std::string{});
}

// "OK" asks the change; the preset shown again replaces the model, so the dialog uses no row.
void PresetDetailsPanel::open_cache_variable_dialog(CacheVariableForm form, std::string old_name) {
    SubmittingCacheVariableDialog dialog(
        std::move(form),
        [this, preset = name_, old_name = std::move(old_name)](const CacheVariableFields& fields) {
            return cache_variable_request_ && cache_variable_request_(cache_variable_change(preset, old_name, fields));
        },
        this);
    dialog.exec();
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
