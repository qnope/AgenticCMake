#pragma once

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"
#include "tool/condition_edits.h"
#include "tool/edit_commands.h"
#include "tool/empty_folder.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// A declared value of a target: its category and its index in it.
struct ValueRef {
    SettingCategory category;
    std::size_t index = 0;

    friend bool operator==(const ValueRef&, const ValueRef&) = default;
};

// The target edits of an edit session: each tool pushes the edit on the session, with the undo text that the
// Target panel uses (for the category Aliases: "Add alias", "Rename alias" and "Remove alias"), or is refused with a message and pushes nothing. A target that is not in the pending project
// is refused with "Unknown target <name>".
class TargetTools {
public:
    using Result = std::expected<void, std::string>;

    explicit TargetTools(EditSession& session);

    Result create_target(const NewTarget& request);
    Result delete_target(std::string_view target);
    Result rename_target(std::string_view target, const std::string& new_name);
    Result change_target_type(std::string_view target, TargetType type);

    Result add_value(std::string_view target, SettingCategory category, std::string value, Visibility visibility);
    Result remove_value(std::string_view target, SettingCategory category, std::size_t index);
    // Removes the values as one command; refused, removing none, when one of them is out of range.
    Result remove_values(std::string_view target, std::vector<ValueRef> values);
    Result change_value(std::string_view target, SettingCategory category, std::size_t index, std::string value);
    Result change_visibility(std::string_view target, SettingCategory category, std::size_t index,
                             Visibility visibility);
    Result add_source(std::string_view target, const std::string& path);
    Result link_package(std::string_view target, const LinkedPackage& package, Visibility visibility);
    // Puts every library of the project in the namespace `ns` (tool::add_namespace), named "Add namespace".
    Result add_namespace(std::string_view ns);
    // Links the Qt modules `Qt6::<module>` to a target, as one edit (qt_link_edits.h).
    Result link_qt_modules(std::string_view target, const std::vector<std::string>& modules, Visibility visibility,
                           bool add_to_vcpkg);
    // Turns the AUTOMOC, AUTOUIC or AUTORCC switch of a target, or of the project, ON or OFF (qt_auto_edits.h).
    Result set_target_auto(std::string_view target, model::QtAuto which, bool on);
    Result set_project_auto(model::QtAuto which, bool on);
    // Moves a target to a folder (move_target_edit.h), or a folder under a new parent (move_folder_edit.h), as one
    // edit named "Move <target>" or "Move <folder>"; `read_folder` reads the folders on disk. A move that changes
    // nothing pushes nothing.
    Result move_target(std::string_view target, std::string_view folder, const FolderReader& read_folder);
    Result move_folder(std::string_view folder, std::string_view new_parent, const FolderReader& read_folder);

    // Sets the reuse of precompiled headers of a target to `other` (precompile_reuse_edits.h), named "Reuse
    // precompiled headers from <other>", or removes it, named "Remove precompiled headers reuse".
    Result set_precompile_reuse(std::string_view target, std::string_view other);
    Result remove_precompile_reuse(std::string_view target);

    // Moves a declared value to the block of `request` (condition_edits.h), named "Set condition".
    Result set_condition(std::string_view target, SettingCategory category, std::size_t index,
                         const ConditionRequest& request);
    // Sets or removes the condition of a directory (condition_edits.h), named "Set directory condition"; the
    // directory is checked by the edit, not by the target check.
    Result set_directory_condition(std::string_view source_path,
                                   const std::optional<cmake::BlockCondition>& condition);

private:
    // Pushes `edit` named by the translation of `text`; refused when `target` is not in the pending project.
    Result push(const char* text, std::string_view target, const EditSession::Edit& edit);
    // Pushes `edit` named `text`, already translated; refused when `target` is not in the pending project.
    Result push_named(const std::string& text, std::string_view target, const EditSession::Edit& edit);
    // Removes the values as one command named by the translation of `text`.
    Result remove_values(const char* text, std::string_view target, std::vector<ValueRef> values);
    // Pushes `edit` named "Move <moved>" when it changes the pending project.
    Result push_move(std::string_view moved, const EditSession::Edit& edit);

    EditSession* session_;
};

}  // namespace agentic_cmake::tool
