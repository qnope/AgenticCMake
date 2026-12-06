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
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

// An entry of the "Add" menu of the Target panel.
struct AddEntry {
    model::SettingCategory category;
    QString text;
};

// The entries of the "Add" menu: Sources first (a file dialog), then the declared values, Alias (a proposed alias),
// Links last (a submenu of link candidates).
std::vector<AddEntry> add_menu_entries();

// Whether the entry of this category is enabled on the target: Alias only on an editable library or executable.
bool add_entry_enabled(model::SettingCategory category, const model::Target& target);

// The alias that Add > Alias proposes: `<project name>::<target>`, `<target>_alias` when the project has no name,
// with a suffix `_2`, `_3`... when the name is already a target or an alias.
std::string proposed_alias(const model::PendingProject& pending, std::string_view target);

enum class LinkKind { Target, Imported, VcpkgPackage };

// An entry of the Links submenu: a name to link, or the "vcpkg package…" entry (empty name).
struct LinkCandidate {
    std::string name;
    LinkKind kind;
    QString text;
};

// The other targets of the project, each named by its first alias when it has one, then the imported targets (`<namespace>::<name>`) that the project already
// links, then "vcpkg package…".
std::vector<LinkCandidate> link_candidates(const model::PendingProject& pending, std::string_view target);

// The visibility of a value added from the panel: INTERFACE on an interface library, PRIVATE otherwise.
model::Visibility default_visibility(model::TargetType type);

// The folder of the directory of a target; a source chosen in it, relative to it.
std::filesystem::path target_folder(const model::PendingProject& pending, std::string_view target);
std::string source_path(const model::PendingProject& pending, std::string_view target,
                        const std::filesystem::path& chosen);

// A declared value of a target: its category and its index in it.
using ValueRef = tool::ValueRef;

// The unlocked declared values among the selected rows of the details, each once, the last index of a category
// first so that they can be removed in this order.
std::vector<ValueRef> removable_values(const model::TargetDetailsModel& details, const QList<QModelIndex>& selected);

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
EditControls edit_controls(const tool::EditSession* session, std::string_view target, bool read_only,
                           bool removable_selection);

}  // namespace agentic_cmake::gui
