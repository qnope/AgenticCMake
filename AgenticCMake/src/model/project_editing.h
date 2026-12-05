#pragma once

#include <filesystem>
#include <memory>

#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// How a project came to be loaded: opened (File > Open, File > New project…, read-only), or configured again
// (Configure, Apply and their undo).
enum class LoadKind { Open, Reconfigure };

// The command stack of the main window and the edit session of the project it shows.
class ProjectEditing {
public:
    ProjectEditing() = default;
    ProjectEditing(const ProjectEditing&) = delete;
    ProjectEditing& operator=(const ProjectEditing&) = delete;
    ProjectEditing(ProjectEditing&&) = delete;
    ProjectEditing& operator=(ProjectEditing&&) = delete;
    ~ProjectEditing() = default;

    [[nodiscard]] CommandStack& stack() { return stack_; }
    // The session of the project shown; null when it is read-only or when nothing is loaded.
    [[nodiscard]] EditSession* session() const { return session_.get(); }

    // A project was loaded. Opened, the stack is cleared and a new session starts on it (none when read-only).
    // Configured again, the stack stays and the session shows the reloaded project, unless edits are pending.
    // Gives true when a new session started.
    bool loaded(LoadKind kind, const Project& project, const std::filesystem::path& source_folder, bool read_only);

private:
    CommandStack stack_;
    // Declared after the stack, whose commands refer to it: it is destroyed first, then the commands.
    std::unique_ptr<EditSession> session_;
};

}  // namespace agentic_cmake::model
