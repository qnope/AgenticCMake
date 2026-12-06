#include "tool/preset_tools.h"

#include <utility>

namespace agentic_cmake::tool {

PresetTools::PresetTools(CommandStack& stack, PresetsStorage storage, PresetEditor::Listener on_presets_changed,
                         PresetEditor::ErrorHandler on_error)
    : editor_(stack, std::move(storage), std::move(on_presets_changed), std::move(on_error)) {}

PresetTools::Result PresetTools::add_preset(presets::PresetKind kind, std::string_view name) {
    return editor_.add(kind, name);
}

PresetTools::Result PresetTools::rename_preset(presets::PresetKind kind, std::string_view old_name,
                                               std::string_view new_name) {
    return editor_.rename(kind, old_name, new_name);
}

PresetTools::Result PresetTools::remove_preset(presets::PresetKind kind, std::string_view name) {
    return editor_.remove(kind, name);
}

PresetTools::Result PresetTools::set_preset_field(const presets::FieldChange& change) {
    return editor_.set_field(change);
}

}  // namespace agentic_cmake::tool
