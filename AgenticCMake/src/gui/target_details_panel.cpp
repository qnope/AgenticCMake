#include "gui/target_details_panel.h"

#include <string>
#include <utility>

#include <QCoreApplication>
#include <QHeaderView>
#include <QItemSelectionModel>

#include "gui/project_tree_panel.h"
#include "model/target_details_model.h"

namespace agentic_cmake::gui {

using model::TargetDetailsModel;

QString no_target_text() { return QCoreApplication::translate("TargetDetailsPanel", "No target selected"); }

TargetSelectionLink::TargetSelectionLink(QItemSelectionModel& selection, Changed changed)
    : selection_(&selection), changed_(std::move(changed)) {
    connect(&selection, &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex& current) { show_node(current); });
}

TargetSelectionLink::~TargetSelectionLink() = default;

void TargetSelectionLink::set_project(model::Project project) {
    project_ = std::move(project);
    if (selection_) {
        selection_->clear();
    }
    show_node({});
}

const std::optional<TargetHeader>& TargetSelectionLink::header() const { return header_; }

TargetDetailsModel* TargetSelectionLink::details() const { return details_.get(); }

void TargetSelectionLink::activate(const QModelIndex& details_index) {
    const auto name = details_index.siblingAtColumn(TargetDetailsModel::ValueColumn)
                          .data(TargetDetailsModel::TargetRole)
                          .toString()
                          .toStdString();
    if (name.empty() || !selection_) {
        return;
    }
    if (const auto node = target_index(*selection_->model(), name); node.isValid()) {
        selection_->setCurrentIndex(node, QItemSelectionModel::ClearAndSelect);
    }
}

// The previous details live until the panel shows the new ones.
void TargetSelectionLink::show_node(const QModelIndex& current) {
    const auto previous = std::move(details_);
    const auto target = project_.find_target(target_name(current));
    header_ = target ? std::optional{target_header(*target)} : std::nullopt;
    if (target) {
        details_ = std::make_unique<TargetDetailsModel>(project_, target->name, project_.aliases());
    }
    if (changed_) {
        changed_();
    }
}

TargetDetailsPanel::TargetDetailsPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.no_target->setText(no_target_text());
    ui_.pages->setCurrentWidget(ui_.empty_page);
}

TargetDetailsPanel::~TargetDetailsPanel() = default;

void TargetDetailsPanel::set_selection_model(QItemSelectionModel& selection) {
    link_ = std::make_unique<TargetSelectionLink>(selection, [this] { show_current(); });
    connect(ui_.tree, &QAbstractItemView::activated, link_.get(),
            [this](const QModelIndex& index) { link_->activate(index); });
}

void TargetDetailsPanel::show_project(const model::Project& project) {
    if (link_) {
        link_->set_project(project);
    }
}

void TargetDetailsPanel::show_current() {
    const auto& header = link_->header();
    ui_.tree->setModel(link_->details());
    if (!header) {
        ui_.pages->setCurrentWidget(ui_.empty_page);
        return;
    }
    ui_.name->setText(header->name);
    ui_.type->setText(header->type);
    ui_.header_layout->setRowVisible(ui_.type, !header->type.isEmpty());
    ui_.definition->setText(header->definition);
    ui_.header_layout->setRowVisible(ui_.definition, !header->definition.isEmpty());
    ui_.mention->setText(header->mention);
    ui_.mention->setVisible(!header->mention.isEmpty());
    auto* columns = ui_.tree->header();
    columns->setStretchLastSection(false);
    columns->setSectionResizeMode(TargetDetailsModel::ValueColumn, QHeaderView::Stretch);
    columns->setSectionResizeMode(TargetDetailsModel::VisibilityColumn, QHeaderView::ResizeToContents);
    ui_.tree->expandAll();
    ui_.pages->setCurrentWidget(ui_.target_page);
}

}  // namespace agentic_cmake::gui
