#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "model/command.h"
#include "model/edit_commands.h"
#include "model/fwd_decls.h"
#include "model/project_writer.h"

namespace agentic_cmake::model {

// Asks the reconfigure of the project; gives the error message when it fails.
using Reconfigure = std::function<std::expected<void, std::string>()>;
// Gives an error of a later undo or redo of Apply.
using ErrorHandler = std::function<void(const std::string& error)>;

// "Apply": writes the file changes of the pending edits, then pushes the Apply command, which reconfigures.
// When a file cannot be written, nothing is pushed, no file is changed and the error is given. When the
// reconfigure fails, the files stay written, the command stays on the stack and the error is given. Without
// pending edits nothing is done. The errors of the later undo and redo of the command go to `on_error`.
std::expected<void, std::string> apply_edits(EditSession& session, Reconfigure reconfigure,
                                             ErrorHandler on_error = {});

// The Apply command: redo writes the new texts and reconfigures, the pending edits become applied; undo writes
// back the old texts, deletes the created files and the created directories left empty, makes the edits pending
// again and reconfigures.
class ApplyCommand : public Command {
public:
    // `created_directories` are the directories created by the files already written by apply_edits.
    ApplyCommand(EditSession& session, std::vector<FileChange> changes,
                 std::vector<std::filesystem::path> created_directories, Reconfigure reconfigure,
                 ErrorHandler on_error);

    void redo() override;
    void undo() override;
    std::string text() const override;

    // The error of the first redo, run by the push of apply_edits.
    [[nodiscard]] const std::optional<std::string>& push_error() const { return push_error_; }

private:
    void reconfigure();
    void report(std::string error);

    EditSession& session_;
    std::vector<FileChange> changes_;
    std::vector<std::filesystem::path> created_directories_;
    Reconfigure reconfigure_;
    ErrorHandler on_error_;
    EditSession::State before_{};
    // True until the end of the first redo, whose files apply_edits already wrote.
    bool pushing_ = true;
    std::optional<std::string> push_error_{};
};

}  // namespace agentic_cmake::model
