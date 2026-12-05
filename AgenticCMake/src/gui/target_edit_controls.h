#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <QList>
#include <QString>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/project_edits.h"

namespace agentic_cmake::gui {

// An entry of the "Add" menu of the Target panel.
struct AddEntry {
    model::SettingCategory category;
    QString text;
};

// The entries of the "Add" menu: Sources first (a file dialog), Links last (a submenu of link candidates).
std::vector<AddEntry> add_menu_entries();

enum class LinkKind { Target, Imported, VcpkgPackage };

// An entry of the Links submenu: a name to link, or the "vcpkg package…" entry (empty name).
struct LinkCandidate {
    std::string name;
    LinkKind kind;
    QString text;
};

// The other targets of the project, then the imported targets (`<namespace>::<name>`) that the project already
// links, then "vcpkg package…".
std::vector<LinkCandidate> link_candidates(const model::PendingProject& pending, std::string_view target);

// The visibility of a value added from the panel: INTERFACE on an interface library, PRIVATE otherwise.
model::Visibility default_visibility(model::TargetType type);

// The folder of the directory of a target; a source chosen in it, relative to it.
std::filesystem::path target_folder(const model::PendingProject& pending, std::string_view target);
std::string source_path(const model::PendingProject& pending, std::string_view target,
                        const std::filesystem::path& chosen);

// A declared value of a target: its category and its index in it.
struct ValueRef {
    model::SettingCategory category;
    std::size_t index = 0;

    friend bool operator==(const ValueRef&, const ValueRef&) = default;
};

// The unlocked declared values among the selected rows of the details, each once, the last index of a category
// first so that they can be removed in this order.
std::vector<ValueRef> removable_values(const model::TargetDetailsModel& details, const QList<QModelIndex>& selected);

// Removes the values, given in the order of removable_values, from a target.
model::EditResult remove_values(const model::PendingProject& pending, std::string_view target,
                                const std::vector<ValueRef>& values);

// Which edit controls of the Target panel are enabled.
struct EditControls {
    bool name = false;
    bool type = false;
    bool add = false;
    bool remove = false;
    bool apply = false;
    bool cancel = false;

    friend bool operator==(const EditControls&, const EditControls&) = default;
};

// No control without a session or in read-only mode. Apply and Cancel need pending edits; the other controls a
// project target, the name and type a target whose name and type are editable, Remove a removable selection.
EditControls edit_controls(const model::EditSession* session, std::string_view target, bool read_only,
                           bool removable_selection);

}  // namespace agentic_cmake::gui
