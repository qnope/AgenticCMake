#include "gui/target_details_panel.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMenu>

#include "gui/link_package_dialog.h"
#include "gui/value_condition_dialog.h"
#include "gui/qt_switches_panel.h"
#include "gui/visibility_delegate.h"
#include "model/target_details_model.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

using model::TargetDetailsModel;
using model::TargetType;

namespace {

// The types a target can be given, those of add_executable and add_library.
constexpr std::array<TargetType, 6> EditableTypes{TargetType::Executable,    TargetType::StaticLibrary,
                                                  TargetType::SharedLibrary, TargetType::ModuleLibrary,
                                                  TargetType::ObjectLibrary, TargetType::InterfaceLibrary};

}  // namespace

TargetDetailsPanel::TargetDetailsPanel(QWidget* parent)
    : QWidget(parent), add_menu_(new QMenu(this)), links_menu_(new QMenu(this)) {
    ui_.setupUi(this);
    ui_.no_target->setText(no_target_text());
    ui_.pages->setCurrentWidget(ui_.empty_page);
    ui_.tree->setItemDelegate(new VisibilityDelegate(ui_.tree));
    for (const auto type : EditableTypes) {
        ui_.type_edit->addItem(type_text(type), static_cast<int>(type));
    }
    fill_add_menu();
    ui_.add->setMenu(add_menu_);
    connect(ui_.remove, &QPushButton::clicked, this, [this] { remove_selected(); });
    connect(ui_.apply, &QPushButton::clicked, this, [this] {
        if (apply_) {
            apply_();
        }
    });
    connect(ui_.cancel, &QPushButton::clicked, this, [this] { link_->cancel(); });
    connect(ui_.name_edit, &QLineEdit::editingFinished, this, [this] { rename_from_header(); });
    connect(ui_.type_edit, &QComboBox::activated, this, [this] { change_type_from_header(); });
    connect(ui_.tree, &QAbstractItemView::doubleClicked, this,
            [this](const QModelIndex& index) { edit_condition(index); });
    for (auto* switches : {ui_.target_switches, ui_.project_switches}) {
        switches->on_change([this](model::QtAuto which, bool on) { return link_->set_qt_auto(which, on); },
                            [this](const std::string& message) { show_result(std::unexpected{message}); });
    }
    update_controls();
}

TargetDetailsPanel::~TargetDetailsPanel() = default;

void TargetDetailsPanel::set_selection_model(QItemSelectionModel& selection) {
    link_ = std::make_unique<TargetSelectionLink>(selection, [this] { show_current(); });
    link_->set_read_only(read_only_);
    connect(ui_.tree, &QAbstractItemView::activated, link_.get(),
            [this](const QModelIndex& index) { link_->activate(index); });
}

void TargetDetailsPanel::show_project(const model::Project& project) {
    tools_ = nullptr;
    if (link_) {
        link_->set_project(project);
    }
}

void TargetDetailsPanel::show_tools(tool::ProjectTools& tools) {
    tools_ = &tools;
    if (link_) {
        link_->set_tools(tools);
    }
}

void TargetDetailsPanel::set_read_only(bool read_only) {
    read_only_ = read_only;
    if (link_) {
        link_->set_read_only(read_only);
    }
    update_controls();
}

void TargetDetailsPanel::on_apply(ApplyCallback callback) { apply_ = std::move(callback); }

void TargetDetailsPanel::show_current() {
    show_details();
    const auto& header = link_->header();
    if (header) {
        show_header(*header, link_->controls(has_removable_selection()));
    }
    const auto switches = link_->qt_switches();
    if (switches) {
        ui_.target_switches->show_states(*switches);
        ui_.project_switches->show_states(*switches);
    }
    update_controls();
    ui_.pages->setCurrentWidget(header ? ui_.target_page : switches ? ui_.project_page : ui_.empty_page);
    ui_.controls->setVisible(switches.has_value());
}

// A new model is expanded, and stays expanded when the pending edits add rows to it.
void TargetDetailsPanel::show_details() {
    auto* details = link_->details();
    if (ui_.tree->model() == details) {
        return;
    }
    ui_.error->clear();
    ui_.tree->setModel(details);
    if (details == nullptr) {
        return;
    }
    auto* columns = ui_.tree->header();
    columns->setStretchLastSection(false);
    columns->setSectionResizeMode(TargetDetailsModel::ValueColumn, QHeaderView::Stretch);
    columns->setSectionResizeMode(TargetDetailsModel::VisibilityColumn, QHeaderView::ResizeToContents);
    columns->setSectionResizeMode(TargetDetailsModel::ConditionColumn, QHeaderView::Interactive);
    ui_.tree->expandAll();
    ui_.tree->resizeColumnToContents(TargetDetailsModel::ConditionColumn);
    ui_.tree->setColumnWidth(TargetDetailsModel::ConditionColumn,
                             condition_column_width(ui_.tree->viewport()->width(),
                                                    ui_.tree->columnWidth(TargetDetailsModel::ConditionColumn)));
    connect(details, &QAbstractItemModel::rowsInserted, ui_.tree, [this] { ui_.tree->expandAll(); });
    connect(ui_.tree->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { update_controls(); });
}

void TargetDetailsPanel::show_header(const TargetHeader& header, const EditControls& controls) {
    ui_.name->setText(header.name);
    ui_.name_edit->setText(header.name);
    ui_.header_layout->setRowVisible(ui_.name, !controls.name);
    ui_.header_layout->setRowVisible(ui_.name_edit, controls.name);
    const auto target = link_->target();
    ui_.type->setText(header.type);
    ui_.header_layout->setRowVisible(ui_.type, !controls.type && !header.type.isEmpty());
    ui_.header_layout->setRowVisible(ui_.type_edit, controls.type);
    if (target) {
        ui_.type_edit->setCurrentIndex(ui_.type_edit->findData(static_cast<int>(target->type)));
    }
    ui_.definition->setText(header.definition);
    ui_.header_layout->setRowVisible(ui_.definition, !header.definition.isEmpty());
    ui_.mention->setText(header.mention);
    ui_.mention->setVisible(!header.mention.isEmpty());
}

void TargetDetailsPanel::update_controls() {
    const auto controls = link_ ? link_->controls(has_removable_selection()) : EditControls{};
    ui_.name_edit->setEnabled(controls.name);
    ui_.type_edit->setEnabled(controls.type);
    ui_.add->setEnabled(controls.add);
    const auto target = link_ ? link_->target() : std::nullopt;
    alias_action_->setEnabled(target && add_entry_enabled(model::SettingCategory::Aliases, *target));
    ui_.remove->setEnabled(controls.remove);
    ui_.apply->setEnabled(controls.apply);
    ui_.cancel->setEnabled(controls.cancel);
    ui_.error->setVisible(!ui_.error->text().isEmpty());
}

bool TargetDetailsPanel::has_removable_selection() const {
    const auto* details = link_ ? link_->details() : nullptr;
    const auto* selection = ui_.tree->selectionModel();
    if (details == nullptr || selection == nullptr || ui_.tree->model() != details) {
        return false;
    }
    const auto selected = selection->selectedIndexes();
    return !removable_values(*details, selected).empty() || reuse_selected(*details, selected);
}

void TargetDetailsPanel::show_result(const std::expected<void, std::string>& done) {
    ui_.error->setText(done ? QString{} : QString::fromStdString(done.error()));
    update_controls();
}

void TargetDetailsPanel::fill_add_menu() {
    for (const auto& entry : add_menu_entries()) {
        if (entry.category == model::SettingCategory::Links) {
            links_menu_->setTitle(entry.text);
            add_menu_->addMenu(links_menu_);
        } else if (entry.category == model::SettingCategory::Sources) {
            add_menu_->addAction(entry.text, this, [this] { add_source(); });
        } else if (entry.category == model::SettingCategory::PrecompileHeaders && entry.reuse) {
            auto* reuse_menu = add_menu_->addMenu(entry.text);
            connect(reuse_menu, &QMenu::aboutToShow, this, [this, reuse_menu] { fill_reuse_menu(*reuse_menu); });
        } else if (entry.category == model::SettingCategory::PrecompileHeaders) {
            add_menu_->addAction(entry.text, this, [this] { add_precompile_header(); });
        } else if (entry.category == model::SettingCategory::Aliases) {
            alias_action_ = add_menu_->addAction(entry.text, this, [this] { add_alias(); });
        } else {
            add_menu_->addAction(entry.text, this, [this, category = entry.category] { add_value(category); });
        }
    }
    connect(links_menu_, &QMenu::aboutToShow, this, [this] { fill_links_menu(); });
}

void TargetDetailsPanel::fill_links_menu() {
    links_menu_->clear();
    if (!link_ || link_->session() == nullptr) {
        return;
    }
    const auto target = link_->target();
    const auto candidates = link_candidates(link_->session()->pending(), target ? target->name : std::string{});
    for (const auto& candidate : candidates) {
        if (candidate.kind == LinkKind::VcpkgPackage) {
            links_menu_->addSeparator();
            links_menu_->addAction(candidate.text, this, [this] { link_package(); });
        } else {
            links_menu_->addAction(candidate.text, this,
                                   [this, name = candidate.name] { show_result(link_->add_link(name)); });
        }
    }
}

void TargetDetailsPanel::add_value(model::SettingCategory category) { edit_added(link_->add_empty_value(category)); }

void TargetDetailsPanel::add_alias() { edit_added(link_->add_alias()); }

void TargetDetailsPanel::edit_added(const std::expected<QModelIndex, std::string>& row) {
    show_result(row ? std::expected<void, std::string>{} : std::unexpected{row.error()});
    if (row && row->isValid()) {
        ui_.tree->setCurrentIndex(*row);
        ui_.tree->edit(*row);
    }
}

// A typed name of a file that does not exist yet is accepted: the file is created by Apply.
void TargetDetailsPanel::add_source() {
    const auto target = link_->target();
    if (!target || link_->session() == nullptr) {
        return;
    }
    const auto& pending = link_->session()->pending();
    const auto chosen = QFileDialog::getSaveFileName(
        this, tr("Add source"), QString::fromStdString(target_folder(pending, target->name).string()), {}, nullptr,
        QFileDialog::DontConfirmOverwrite);
    if (!chosen.isEmpty()) {
        show_result(link_->add_source(source_path(pending, target->name, chosen.toStdString())));
    }
}

void TargetDetailsPanel::link_package() {
    LinkPackageDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        show_result(link_->link(dialog.fields()));
    }
}

void TargetDetailsPanel::rename_from_header() {
    const auto target = link_ ? link_->target() : std::nullopt;
    const auto name = ui_.name_edit->text().trimmed().toStdString();
    if (!target || name == target->name) {
        return;
    }
    const auto done = link_->rename(name);
    if (!done) {
        ui_.name_edit->setText(QString::fromStdString(target->name));
    }
    show_result(done);
}

void TargetDetailsPanel::change_type_from_header() {
    const auto target = link_ ? link_->target() : std::nullopt;
    const auto type = static_cast<TargetType>(ui_.type_edit->currentData().toInt());
    if (!target || type == target->type) {
        return;
    }
    const auto done = link_->change_type(type);
    if (!done) {
        ui_.type_edit->setCurrentIndex(ui_.type_edit->findData(static_cast<int>(target->type)));
    }
    show_result(done);
}

// The dialog pushes only a new option; the condition is set here, on OK.
void TargetDetailsPanel::edit_condition(const QModelIndex& index) {
    const auto* details = link_ ? link_->details() : nullptr;
    const auto target = link_ ? link_->target() : std::nullopt;
    if (tools_ == nullptr || details == nullptr || !target || ui_.tree->model() != details) {
        return;
    }
    const auto value = condition_value(*details, index, read_only_);
    if (!value) {
        return;
    }
    ValueConditionDialog dialog(*tools_, ValueSubject{.target = target->name, .category = value->category,
                                                      .index = value->index},
                                this);
    if (dialog.exec() == QDialog::Accepted) {
        show_result(tools_->set_condition(target->name, value->category, value->index, dialog.request()));
    }
}

}  // namespace agentic_cmake::gui
