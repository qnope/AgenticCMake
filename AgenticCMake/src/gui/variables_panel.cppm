module;

#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QWidget>

#include "ui_variables_panel.h"

#include <utility>
#include <vector>

export module agentic_cmake.gui.variables_panel;

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.gui.variables_model;

export namespace agentic_cmake::gui {

// The read-only panel of the cache variables, with a name filter and an "Advanced" checkbox.
class VariablesPanel : public QWidget {
public:
    explicit VariablesPanel(QWidget* parent = nullptr) : QWidget(parent) {
        ui_.setupUi(this);
        ui_.table->setModel(&model_);
        size_columns();
        connect(ui_.filter, &QLineEdit::textChanged, this,
                [this](const QString& text) { model_.set_filter(text); });
        connect(ui_.advanced, &QCheckBox::toggled, this,
                [this](bool checked) { model_.set_show_advanced(checked); });
    }

    void show_entries(std::vector<cmake::CacheEntry> entries) { model_.set_entries(std::move(entries)); }

private:
    // Name and Type fit their contents; Value takes the remaining width.
    void size_columns() {
        auto* header = ui_.table->horizontalHeader();
        header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        header->setSectionResizeMode(1, QHeaderView::Stretch);
        header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    }

    Ui::VariablesPanel ui_;
    VariablesModel model_;
};

}  // namespace agentic_cmake::gui
