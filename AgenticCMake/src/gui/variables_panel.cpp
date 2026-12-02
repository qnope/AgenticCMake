#include "gui/variables_panel.h"

#include <algorithm>
#include <utility>

#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QTableView>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::gui {

int name_column_width(ColumnWidths widths) {
    const int available = widths.viewport - widths.type - MinimalValueWidth;
    return std::max(std::min(widths.contents, available), MinimalNameWidth);
}

VariablesPanel::VariablesPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.table->setModel(&model_);
    size_columns();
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
    fit_name_column();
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

}  // namespace agentic_cmake::gui
