#pragma once

#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QString>
#include <QWidget>

#include "cmake/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "loader/project_source.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "model/variables_model.h"
#include "tool/fwd_decls.h"
#include "tool/option_usage.h"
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

// Which option buttons of the Variables panel are enabled.
struct OptionButtons {
    bool create = false;
    bool edit = false;
    bool remove = false;

    friend bool operator==(const OptionButtons&, const OptionButtons&) = default;
};

// "New option…" is enabled unless read-only; "Edit option…" and "Delete option" need the row of an editable
// declared option (B27); read-only disables every button. `selected` is the row of the current entry, if any.
OptionButtons option_buttons(const std::optional<model::OptionRow>& selected, bool read_only);

// The text of the box that asks to confirm a rename or a delete with its usage report (B19); none when the report
// is empty: the edit is pushed without confirmation.
std::optional<QString> confirmation_text(const std::vector<std::string>& report);

// The usage report to confirm before the edit of the option `name` into `request`: the rename report (B19) when the
// request renames it, empty otherwise.
std::vector<std::string> edit_usage_report(const model::PendingProject& pending, std::string_view name,
                                           const cmake::OptionCall& request,
                                           const std::vector<tool::LockedUse>& locked_uses);

// The locked uses (B12) of each declared option of the project, by option name, read from the texts of its files.
using OptionLockedUses = std::map<std::string, std::vector<tool::LockedUse>, std::less<>>;
OptionLockedUses option_locked_uses(const loader::FileTexts& texts, const model::Project& project);

// The panel of the cache variables, with a name filter and an "Advanced" checkbox. The values are
// edited in the table: each edit goes to the edit callback, and the panel shows the pending values it is
// given; "Configure" and "Cancel" call their callbacks. "New option…", "Edit option…" and "Delete option" open the
// option dialog or delete the option of the current row through the tools, after a confirmation when the usage
// report of a rename or a delete is not empty.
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
    // Read-only: the values cannot be edited, the "Configure" and "Cancel" buttons are hidden and the option
    // buttons disabled.
    void set_read_only(bool read_only);
    // The tools the options are edited through, which outlive the panel.
    void show_tools(tool::ProjectTools& tools);
    // The declared options of the pending project.
    void show_options(std::vector<model::DeclaredOption> options);
    // The locked uses of the declared options of the loaded project, reported before a rename or a delete.
    void show_locked_uses(OptionLockedUses locked_uses);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    // Name fits its contents but leaves Value a minimal width; Value takes the rest; Type fits its contents.
    void size_columns();
    void fit_name_column() const;
    void connect_buttons();
    void update_buttons() const;
    void update_option_buttons() const;
    // The declared option of the current row, if any.
    [[nodiscard]] std::optional<model::DeclaredOption> current_option() const;
    [[nodiscard]] std::optional<model::PendingProject> pending_project() const;
    [[nodiscard]] std::vector<tool::LockedUse> locked_uses_of(std::string_view name) const;
    void create_option();
    void edit_option();
    void delete_option();
    // True when the report is empty, or when the user confirms it.
    [[nodiscard]] bool confirmed(const QString& title, const std::vector<std::string>& report);
    void show_result(const std::expected<void, std::string>& done);

    Ui::VariablesPanel ui_;
    model::VariablesModel model_;
    Callback configure_;
    Callback cancel_;
    tool::ProjectTools* tools_ = nullptr;
    std::vector<model::DeclaredOption> options_;
    OptionLockedUses locked_uses_;
};

}  // namespace agentic_cmake::gui
