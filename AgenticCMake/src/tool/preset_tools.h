#pragma once

#include <expected>
#include <string>
#include <string_view>

#include "presets/preset_edits.h"
#include "tool/fwd_decls.h"
#include "tool/preset_commands.h"

namespace agentic_cmake::tool {

// The preset tools of a loaded project: each one writes CMakePresets.json at once and pushes on the undo stack a
// command that undoes and redoes the write, then calls `on_presets_changed`, which is called again after each undo
// or redo. A refused edit, or a file that cannot be read or written, writes nothing, pushes nothing and gives the
// message.
class PresetTools {
public:
    using Result = std::expected<void, std::string>;

    PresetTools(CommandStack& stack, PresetsStorage storage, PresetEditor::Listener on_presets_changed,
                PresetEditor::ErrorHandler on_error = {});

    Result add_preset(presets::PresetKind kind, std::string_view name);
    Result rename_preset(presets::PresetKind kind, std::string_view old_name, std::string_view new_name);
    Result remove_preset(presets::PresetKind kind, std::string_view name);
    Result set_preset_field(const presets::FieldChange& change);
    Result set_preset_cache_variable(const presets::CacheVariableChange& change);
    Result remove_preset_cache_variable(std::string_view preset, std::string_view name);

private:
    PresetEditor editor_;
};

}  // namespace agentic_cmake::tool
