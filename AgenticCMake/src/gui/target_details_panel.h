#pragma once

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <QWidget>

#include "gui/fwd_decls.h"
#include "gui/target_edit_controls.h"
#include "gui/target_selection_link.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "tool/fwd_decls.h"
#include "ui_target_details_panel.h"

namespace agentic_cmake::gui {

// The value whose condition a double click on `index` of the details edits: the Condition cell of a value whose
// condition is editable (B22); none in read-only mode, on a locked value or on another cell.
std::optional<ValueRef> condition_value(const model::TargetDetailsModel& details, const QModelIndex& index,
                                        bool read_only);

// The width of the Condition column of the details: its contents width, at most a third of the view width (and
// at most 120 px when the view has no width yet), so that the Value column, which stretches, keeps the most room.
int condition_column_width(int view_width, int contents_width);

// The panel of the current target: its header and the tree of its details, or "No target selected".
// On the tools of an editable project, its name and type are editable when the target allows it, "Add" adds a value of a
// category, "Remove" removes the selected unlocked values, "Apply" and "Cancel" act on the pending edits; a double
// click on the Condition cell of an editable value opens the value condition dialog, whose OK sets the condition.
class TargetDetailsPanel : public QWidget {
public:
    using ApplyCallback = std::function<void()>;

    explicit TargetDetailsPanel(QWidget* parent = nullptr);
    ~TargetDetailsPanel() override;

    // Links the panel to the shared selection model of the project tree, which outlives the panel.
    void set_selection_model(QItemSelectionModel& selection);

    // The project whose targets are shown, read-only; nothing is selected any more.
    void show_project(const model::Project& project);
    // The tools whose pending project is shown and edited, which outlive the panel; nothing is selected.
    void show_tools(tool::ProjectTools& tools);
    // Read-only: no edit control is enabled.
    void set_read_only(bool read_only);
    // Called by "Apply".
    void on_apply(ApplyCallback callback);

private:
    void show_current();
    void show_details();
    void show_header(const TargetHeader& header, const EditControls& controls);
    void update_controls();
    [[nodiscard]] bool has_removable_selection() const;
    void show_result(const std::expected<void, std::string>& done);

    void fill_add_menu();
    void fill_links_menu();
    // The precompiled header edits (target_details_precompile.cpp).
    [[nodiscard]] tool::EditSession* editable_session() const;
    void fill_reuse_menu(QMenu& menu);
    void add_precompile_header();
    void remove_selected();
    void add_value(model::SettingCategory category);
    void add_alias();
    // Opens the cell editor of an added row, or shows why the value was not added.
    void edit_added(const std::expected<QModelIndex, std::string>& row);
    void add_source();
    void link_package();
    void rename_from_header();
    void change_type_from_header();
    void edit_condition(const QModelIndex& index);

    Ui::TargetDetailsPanel ui_;
    std::unique_ptr<TargetSelectionLink> link_;
    QMenu* add_menu_ = nullptr;
    QMenu* links_menu_ = nullptr;
    tool::ProjectTools* tools_ = nullptr;
    QAction* alias_action_ = nullptr;
    bool read_only_ = false;
    ApplyCallback apply_;
};

}  // namespace agentic_cmake::gui
