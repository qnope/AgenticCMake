#pragma once

#include <functional>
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

// The "Configure" and "Cancel" buttons are enabled only while the model has pending changes.
bool buttons_enabled(const model::VariablesModel& model);

// The "Configure" and "Cancel" buttons are shown only while the model is not read-only.
bool buttons_visible(const model::VariablesModel& model);

// The panel of the cache variables, with a name filter and an "Advanced" checkbox. The values are
// edited in the table, each edit a command on the command stack; "Configure" pushes the command that
// hands the pending changes to its callback, "Cancel" undoes the pending edits.
class VariablesPanel : public QWidget {
public:
    explicit VariablesPanel(QWidget* parent = nullptr);

    using ConfigureCallback = std::function<void(std::vector<cmake::CacheEntry>)>;

    // Shows the entries, with no pending change.
    void show_entries(std::vector<cmake::CacheEntry> entries);
    void on_configure(ConfigureCallback callback);
    // The stack the edits and Configure are pushed on, instead of the model's own one.
    void set_command_stack(model::CommandStack& stack);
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
    ConfigureCallback configure_;
};

}  // namespace agentic_cmake::gui
