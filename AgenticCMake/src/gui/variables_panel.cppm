module;

#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTableView>
#include <QWidget>

#include <algorithm>

#include "ui_variables_panel.h"

#include <utility>
#include <vector>

export module agentic_cmake.gui.variables_panel;

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.model.variables_model;

export namespace agentic_cmake::gui {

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
        const int contents = table.columnWidth(0);
        const int available = table.viewport()->width() - table.columnWidth(2) - MinimalValueWidth;
        table.setColumnWidth(0, std::max(std::min(contents, available), MinimalNameWidth));
    }

    static constexpr int MinimalValueWidth = 120;
    static constexpr int MinimalNameWidth = 80;

    Ui::VariablesPanel ui_;
    model::VariablesModel model_;
};

}  // namespace agentic_cmake::gui
