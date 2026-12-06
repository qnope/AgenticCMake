#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "presets/cache_variable_edit.h"
#include "presets/preset_edits.h"
#include "tool/command.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The text of a CMakePresets.json, or nullopt when there is no file.
using PresetsText = std::optional<std::string>;

// Reads and writes the text of a CMakePresets.json; each gives an error message when it fails. Reading a
// missing file gives nullopt, and writing nullopt removes the file.
struct PresetsStorage {
    std::function<std::expected<PresetsText, std::string>()> read;
    std::function<std::expected<void, std::string>(const PresetsText& text)> write;
};

// The CMakePresets.json at `file`.
PresetsStorage disk_presets_storage(std::filesystem::path file);

// The preset edits of a project: each one writes CMakePresets.json at once, then pushes on `stack` a command
// named after the edit, whose undo writes back the text before and whose redo writes the text after. A refused
// edit or a file that cannot be read or written pushes nothing and gives the error message. `on_changed` is
// called after each write, so that the caller reads the presets again; the errors of a later undo or redo go
// to `on_error`.
class PresetEditor {
public:
    using Listener = std::function<void()>;
    using ErrorHandler = std::function<void(const std::string& error)>;
    using Result = std::expected<void, std::string>;

    PresetEditor(CommandStack& stack, PresetsStorage storage, Listener on_changed, ErrorHandler on_error = {});

    Result set_field(const presets::FieldChange& change);
    Result add(presets::PresetKind kind, std::string_view name);
    Result rename(presets::PresetKind kind, std::string_view old_name, std::string_view new_name);
    Result remove(presets::PresetKind kind, std::string_view name);
    // "Add cache variable NAME" when the change has no old name, "Edit cache variable NAME" when the old name is
    // the new one, else "Rename cache variable OLD to NEW".
    Result set_cache_variable(const presets::CacheVariableChange& change);
    Result remove_cache_variable(std::string_view preset, std::string_view name);

private:
    using Edit = std::function<std::expected<std::string, std::string>(std::string_view text)>;

    Result push_edit(std::string command_text, const Edit& edit);

    CommandStack& stack_;
    PresetsStorage storage_;
    Listener on_changed_;
    ErrorHandler on_error_;
};

// One preset edit: redo writes `after`, undo writes `before` (removes the file when the edit created it); each write calls `on_changed`, a failed one
// gives its error to `on_error`. The first redo, run by the push, only calls `on_changed`: PresetEditor has
// already written `after`.
class PresetCommand : public Command {
public:
    PresetCommand(std::string text, PresetsText before, std::string after, PresetsStorage storage,
                  PresetEditor::Listener on_changed, PresetEditor::ErrorHandler on_error);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    void write(const PresetsText& text);

    std::string text_;
    PresetsText before_;
    std::string after_;
    bool pushing_ = true;
    PresetsStorage storage_;
    PresetEditor::Listener on_changed_;
    PresetEditor::ErrorHandler on_error_;
};

}  // namespace agentic_cmake::tool
