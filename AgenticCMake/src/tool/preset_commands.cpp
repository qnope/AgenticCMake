#include "tool/preset_commands.h"

#include <fstream>
#include <memory>
#include <ranges>
#include <sstream>
#include <system_error>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "presets/preset_references.h"
#include "tool/command_stack.h"

namespace agentic_cmake::tool {

namespace {

namespace fs = std::filesystem;

// The translation of `text` (marked with QT_TRANSLATE_NOOP in the context "PresetCommands"), with its one %1
// replaced by `first`.
std::string tr(const char* text, std::string_view first) {
    return QCoreApplication::translate("PresetCommands", text).arg(QString::fromUtf8(first)).toStdString();
}

// The translation of `text`, with its %1 and %2 replaced by `first` and `second`.
std::string tr(const char* text, std::string_view first, std::string_view second) {
    return QCoreApplication::translate("PresetCommands", text)
        .arg(QString::fromUtf8(first), QString::fromUtf8(second))
        .toStdString();
}

std::expected<PresetsText, std::string> read_file(const fs::path& file) {
    std::error_code error;
    if (!fs::exists(file, error)) {
        return std::nullopt;
    }
    std::ifstream stream{file, std::ios::binary};
    std::ostringstream text;
    if (!fs::is_regular_file(file, error) || !stream || !(text << stream.rdbuf())) {
        return std::unexpected{tr(QT_TRANSLATE_NOOP("PresetCommands", "Cannot read %1"), file.generic_string())};
    }
    return text.str();
}

std::expected<void, std::string> remove_file(const fs::path& file) {
    std::error_code error;
    if (fs::remove(file, error); error) {
        return std::unexpected{tr(QT_TRANSLATE_NOOP("PresetCommands", "Cannot remove %1"), file.generic_string())};
    }
    return {};
}

std::expected<void, std::string> write_file(const fs::path& file, const PresetsText& text) {
    if (!text) {
        return remove_file(file);
    }
    std::ofstream stream{file, std::ios::binary | std::ios::trunc};
    stream << *text;
    stream.close();
    if (stream.fail()) {
        return std::unexpected{tr(QT_TRANSLATE_NOOP("PresetCommands", "Cannot write %1"), file.generic_string())};
    }
    return {};
}

// The field named by `path`, such as "cacheVariables.CMAKE_BUILD_TYPE".
std::string field_name(const std::vector<std::string>& path) {
    return path | std::views::join_with('.') | std::ranges::to<std::string>();
}

// The name of the command of `change`: an add, an edit or a rename.
std::string cache_variable_command(const presets::CacheVariableChange& change) {
    const std::string& name = change.variable.name;
    if (change.old_name.empty()) {
        return tr(QT_TRANSLATE_NOOP("PresetCommands", "Add cache variable %1"), name);
    }
    if (change.old_name == name) {
        return tr(QT_TRANSLATE_NOOP("PresetCommands", "Edit cache variable %1"), name);
    }
    return tr(QT_TRANSLATE_NOOP("PresetCommands", "Rename cache variable %1 to %2"), change.old_name, name);
}

}  // namespace

PresetsStorage disk_presets_storage(fs::path file) {
    return PresetsStorage{.read = [file] { return read_file(file); },
                          .write = [file](const PresetsText& text) { return write_file(file, text); }};
}

PresetEditor::PresetEditor(CommandStack& stack, PresetsStorage storage, Listener on_changed, ErrorHandler on_error)
    : stack_(stack), storage_(std::move(storage)), on_changed_(std::move(on_changed)), on_error_(std::move(on_error)) {}

PresetEditor::Result PresetEditor::set_field(const presets::FieldChange& change) {
    return push_edit(tr(QT_TRANSLATE_NOOP("PresetCommands", "Change %1 of %2"), field_name(change.path), change.preset),
                     [&change](std::string_view text) { return presets::apply_field_change(text, change); });
}

PresetEditor::Result PresetEditor::add(presets::PresetKind kind, std::string_view name) {
    return push_edit(tr(QT_TRANSLATE_NOOP("PresetCommands", "Add preset %1"), name),
                     [kind, name](std::string_view text) { return presets::add_preset(text, kind, name); });
}

PresetEditor::Result PresetEditor::rename(presets::PresetKind kind, std::string_view old_name,
                                          std::string_view new_name) {
    return push_edit(tr(QT_TRANSLATE_NOOP("PresetCommands", "Rename preset %1 to %2"), old_name, new_name),
                     [&](std::string_view text) { return presets::rename_preset(text, kind, old_name, new_name); });
}

PresetEditor::Result PresetEditor::remove(presets::PresetKind kind, std::string_view name) {
    return push_edit(tr(QT_TRANSLATE_NOOP("PresetCommands", "Delete preset %1"), name),
                     [kind, name](std::string_view text) { return presets::delete_preset(text, kind, name); });
}

PresetEditor::Result PresetEditor::set_cache_variable(const presets::CacheVariableChange& change) {
    return push_edit(cache_variable_command(change),
                     [&change](std::string_view text) { return presets::set_cache_variable(text, change); });
}

PresetEditor::Result PresetEditor::remove_cache_variable(std::string_view preset, std::string_view name) {
    return push_edit(tr(QT_TRANSLATE_NOOP("PresetCommands", "Remove cache variable %1"), name),
                     [preset, name](std::string_view text) {
                         return presets::remove_cache_variable(text, preset, name);
                     });
}

PresetEditor::Result PresetEditor::push_edit(std::string command_text, const Edit& edit) {
    auto before = storage_.read();
    if (!before) {
        return std::unexpected{before.error()};
    }
    auto after = edit(before->value_or(""));
    if (!after) {
        return std::unexpected{after.error()};
    }
    if (auto written = storage_.write(*after); !written) {
        return written;
    }
    stack_.push(std::make_unique<PresetCommand>(std::move(command_text), std::move(*before), std::move(*after),
                                                storage_, on_changed_, on_error_));
    return {};
}

PresetCommand::PresetCommand(std::string text, PresetsText before, std::string after, PresetsStorage storage,
                             PresetEditor::Listener on_changed, PresetEditor::ErrorHandler on_error)
    : text_(std::move(text)),
      before_(std::move(before)),
      after_(std::move(after)),
      storage_(std::move(storage)),
      on_changed_(std::move(on_changed)),
      on_error_(std::move(on_error)) {}

void PresetCommand::redo() {
    if (pushing_) {
        pushing_ = false;
        on_changed_();
        return;
    }
    write(after_);
}

void PresetCommand::undo() { write(before_); }

std::string PresetCommand::text() const { return text_; }

void PresetCommand::write(const PresetsText& text) {
    if (auto written = storage_.write(text); !written && on_error_) {
        on_error_(written.error());
    }
    on_changed_();
}

}  // namespace agentic_cmake::tool
