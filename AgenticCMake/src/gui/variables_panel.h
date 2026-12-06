#pragma once

#include <functional>
#include <vector>

#include <QWidget>

#include "cmake/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "model/variables_model.h"
#include "tool/fwd_decls.h"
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

// The "Configure" and "Cancel" buttons are enabled only while the model has pending values.
bool buttons_enabled(const model::VariablesModel& model);

// The "Configure" and "Cancel" buttons are shown only while the model is not read-only.
bool buttons_visible(const model::VariablesModel& model);

// The edit callback of the model: an edit of a value cell sets the variable through the tools; a value they refuse
// stays unchanged.
model::VariablesModel::EditFunction variable_edit(tool::ProjectTools& tools);

// The entries whose value is pending in the tools, with this value, in the order of the cache.
std::vector<cmake::CacheEntry> pending_values(const tool::ProjectTools& tools);

// The panel of the cache variables, with a name filter and an "Advanced" checkbox. The values are
// edited in the table: each edit goes to the edit callback, and the panel shows the pending values it is
// given; "Configure" and "Cancel" call their callbacks.
class VariablesPanel : public QWidget {
public:
    explicit VariablesPanel(QWidget* parent = nullptr);

    using Callback = std::function<void()>;

    // Shows the entries, with no pending value.
    void show_entries(std::vector<cmake::CacheEntry> entries);
    // Shows these values as pending.
    void show_pending(const std::vector<cmake::CacheEntry>& pending);
    void on_edit(model::VariablesModel::EditFunction callback);
    void on_configure(Callback callback);
    void on_cancel(Callback callback);
    // Read-only: the values cannot be edited and the "Configure" and "Cancel" buttons are hidden.
    void set_read_only(bool read_only);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    // Name fits its contents but leaves Value a minimal width; Value takes the rest; Type fits its contents.
    void size_columns();
    void fit_name_column() const;
    void connect_buttons();
    void update_buttons() const;

    Ui::VariablesPanel ui_;
    model::VariablesModel model_;
    Callback configure_;
    Callback cancel_;
};

}  // namespace agentic_cmake::gui
