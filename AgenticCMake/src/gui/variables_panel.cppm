module;

#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTableView>
#include <QWidget>

#include "ui_variables_panel.h"

export module agentic_cmake.gui.variables_panel;

import std;

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.model.variables_model;

export namespace agentic_cmake::gui {

constexpr int MinimalValueWidth = 120;
constexpr int MinimalNameWidth = 80;

// The widths the Name column is fitted from.
struct ColumnWidths {
    int contents = 0;  // of the names
    int viewport = 0;  // of the table
    int type = 0;      // of the Type column
};

// Name fits its contents but leaves Value a minimal width, and never goes below its own minimal width.
int name_column_width(ColumnWidths widths) {
    const int available = widths.viewport - widths.type - MinimalValueWidth;
    return std::max(std::min(widths.contents, available), MinimalNameWidth);
}

// The read-only panel of the cache variables, with a name filter and an "Advanced" checkbox.
class VariablesPanel : public QWidget {
public:
    explicit VariablesPanel(QWidget* parent = nullptr) : QWidget(parent) {
        ui_.setupUi(this);
        ui_.table->setModel(&model_);
        size_columns();
        connect(ui_.filter, &QLineEdit::textChanged, this,
                [this](const QString& text) {
                    model_.set_name_filter(text);
                    fit_name_column();
                });
        connect(ui_.advanced, &QCheckBox::toggled, this,
                [this](bool checked) {
                    model_.set_show_advanced(checked);
                    fit_name_column();
                });
    }

    void show_entries(std::vector<cmake::CacheEntry> entries) {
        model_.set_entries(std::move(entries));
        fit_name_column();
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        fit_name_column();
    }

    void showEvent(QShowEvent* event) override {
        QWidget::showEvent(event);
        fit_name_column();
    }

private:
    // Name fits its contents but leaves Value a minimal width; Value takes the rest; Type fits its contents.
    void size_columns() {
        auto* header = ui_.table->horizontalHeader();
        header->setSectionResizeMode(0, QHeaderView::Interactive);
        header->setSectionResizeMode(1, QHeaderView::Stretch);
        header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    }

    void fit_name_column() const {
        auto& table = *ui_.table;
        table.resizeColumnToContents(0);
        table.setColumnWidth(0, name_column_width({.contents = table.columnWidth(0),
                                                   .viewport = table.viewport()->width(),
                                                   .type = table.columnWidth(2)}));
    }

    Ui::VariablesPanel ui_;
    model::VariablesModel model_;
};

}  // namespace agentic_cmake::gui
