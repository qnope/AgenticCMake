#pragma once

#include <vector>

#include <QWidget>

#include "cmake/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "model/variables_model.h"
#include "ui_variables_panel.h"

namespace agentic_cmake::gui {

constexpr int MinimalValueWidth = 120;
constexpr int MinimalNameWidth = 80;

// The widths the Name column is fitted from.
struct ColumnWidths {
    int contents = 0;  // of the names
    int viewport = 0;  // of the table
    int type = 0;      // of the Type column
};

// Name fits its contents but leaves Value a minimal width, and never goes below its own minimal width.
int name_column_width(ColumnWidths widths);

// The read-only panel of the cache variables, with a name filter and an "Advanced" checkbox.
class VariablesPanel : public QWidget {
public:
    explicit VariablesPanel(QWidget* parent = nullptr);

    void show_entries(std::vector<cmake::CacheEntry> entries);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    // Name fits its contents but leaves Value a minimal width; Value takes the rest; Type fits its contents.
    void size_columns();
    void fit_name_column() const;

    Ui::VariablesPanel ui_;
    model::VariablesModel model_;
};

}  // namespace agentic_cmake::gui
