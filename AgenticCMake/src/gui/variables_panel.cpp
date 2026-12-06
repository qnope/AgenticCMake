#include "gui/variables_panel.h"

#include <algorithm>
#include <string>
#include <utility>

#include <QCheckBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>

#include "cmake/cmake_cache.h"
#include "gui/variable_delegate.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

int name_column_width(ColumnWidths widths) {
    const int available = widths.viewport - widths.type - MinimalValueWidth;
    return std::max(std::min(widths.contents, available), MinimalNameWidth);
}

bool buttons_enabled(const model::VariablesModel& model) { return model.has_pending(); }

bool buttons_visible(const model::VariablesModel& model) { return !model.is_read_only(); }

model::VariablesModel::EditFunction variable_edit(tool::ProjectTools& tools) {
    return [&tools](const std::string& name, const std::string& value) { (void)tools.set_variable(name, value); };
}

std::vector<cmake::CacheEntry> pending_values(const tool::ProjectTools& tools) {
    auto variables = tools.variables().value_or(std::vector<tool::VariableEntry>{});
    std::vector<cmake::CacheEntry> pending;
    for (auto& variable : variables) {
        if (variable.pending) {
            pending.push_back(std::move(variable.entry));
        }
    }
    return pending;
}

VariablesPanel::VariablesPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.table->setModel(&model_);
    ui_.table->setItemDelegate(new VariableDelegate(ui_.table));
    size_columns();
    connect_buttons();
    connect(ui_.filter, &QLineEdit::textChanged, this, [this](const QString& text) {
        model_.set_name_filter(text);
        fit_name_column();
    });
    connect(ui_.advanced, &QCheckBox::toggled, this, [this](bool checked) {
        model_.set_show_advanced(checked);
        fit_name_column();
    });
}

void VariablesPanel::show_entries(std::vector<cmake::CacheEntry> entries) {
    model_.set_entries(std::move(entries));
    update_buttons();  // the model forgets its pending values only after its reset
    update_option_buttons();
    fit_name_column();
}

void VariablesPanel::show_pending(const std::vector<cmake::CacheEntry>& pending) {
    model_.set_pending(pending);
    update_buttons();  // also when the filter hides every row
}

void VariablesPanel::on_edit(model::VariablesModel::EditFunction callback) {
    model_.set_edit_function(std::move(callback));
}

void VariablesPanel::on_configure(Callback callback) { configure_ = std::move(callback); }

void VariablesPanel::on_cancel(Callback callback) { cancel_ = std::move(callback); }

void VariablesPanel::set_read_only(bool read_only) {
    model_.set_read_only(read_only);
    const bool visible = buttons_visible(model_);
    ui_.configure->setHidden(!visible);
    ui_.cancel->setHidden(!visible);
    update_option_buttons();
}

void VariablesPanel::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fit_name_column();
}

void VariablesPanel::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    fit_name_column();
}

void VariablesPanel::size_columns() {
    auto* header = ui_.table->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Interactive);
    header->setSectionResizeMode(1, QHeaderView::Stretch);
    header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
}

void VariablesPanel::fit_name_column() const {
    auto& table = *ui_.table;
    table.resizeColumnToContents(0);
    table.setColumnWidth(0, name_column_width({.contents = table.columnWidth(0),
                                               .viewport = table.viewport()->width(),
                                               .type = table.columnWidth(2)}));
}

void VariablesPanel::connect_buttons() {
    connect(&model_, &QAbstractItemModel::dataChanged, this, [this] { update_buttons(); });
    connect(ui_.cancel, &QPushButton::clicked, this, [this] {
        if (cancel_) {
            cancel_();
        }
    });
    connect(ui_.configure, &QPushButton::clicked, this, [this] {
        if (configure_) {
            configure_();
        }
    });
    connect(ui_.table->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this] { update_option_buttons(); });
    connect(&model_, &QAbstractItemModel::modelReset, this, [this] { update_option_buttons(); });
    connect(ui_.new_option, &QPushButton::clicked, this, [this] { create_option(); });
    connect(ui_.edit_option, &QPushButton::clicked, this, [this] { edit_option(); });
    connect(ui_.delete_option, &QPushButton::clicked, this, [this] { delete_option(); });
}

void VariablesPanel::update_buttons() const {
    const bool enabled = buttons_enabled(model_);
    ui_.configure->setEnabled(enabled);
    ui_.cancel->setEnabled(enabled);
}

}  // namespace agentic_cmake::gui
