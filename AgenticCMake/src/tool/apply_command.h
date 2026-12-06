#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "tool/command.h"
#include "tool/edit_commands.h"
#include "tool/fwd_decls.h"
#include "tool/move_writes.h"
#include "tool/project_writer.h"

namespace agentic_cmake::tool {

// Asks the reconfigure of the project; gives the error message when it fails.
using Reconfigure = std::function<std::expected<void, std::string>()>;
// Gives an error of a later undo or redo of Apply.
using ErrorHandler = std::function<void(const std::string& error)>;

// "Apply": moves the files and folders of the pending disk moves, deletes the folders that the pending project no
// longer has, writes the file changes of the pending edits, then pushes the Apply command, which reconfigures.
// When a move cannot be done or a file cannot be written, nothing is pushed, nothing is changed on disk and the
// error is given. When the
// reconfigure fails, the files stay written, the command stays on the stack and the error is given. Without
// pending edits nothing is done. The errors of the later undo and redo of the command go to `on_error`.
std::expected<void, std::string> apply_edits(EditSession& session, Reconfigure reconfigure,
                                             ErrorHandler on_error = {});

// The Apply command: redo moves and deletes as Apply does, writes the new texts and reconfigures, the pending edits
// become applied; undo writes back the old texts, deletes the created files and the created directories left empty,
// writes back the deleted folders, moves the files and folders back, makes the edits pending again and
// reconfigures.
class ApplyCommand : public Command {
public:
    // What apply_edits already did on disk: `moves` (with the `deleted` folders), then the `changes` written, which
    // created the `created_directories`.
    struct Written {
        MovePlan moves{};
        std::vector<DeletedFolder> deleted{};
        std::vector<FileChange> changes{};
        std::vector<std::filesystem::path> created_directories{};
    };

    ApplyCommand(EditSession& session, Written written, Reconfigure reconfigure, ErrorHandler on_error);

    void redo() override;
    void undo() override;
    std::string text() const override;

    // The error of the first redo, run by the push of apply_edits.
    [[nodiscard]] const std::optional<std::string>& push_error() const { return push_error_; }

private:
    void reconfigure();
    void report(std::string error);

    EditSession& session_;
    Written written_;
    Reconfigure reconfigure_;
    ErrorHandler on_error_;
    EditSession::State before_{};
    // True until the end of the first redo, whose files apply_edits already wrote.
    bool pushing_ = true;
    std::optional<std::string> push_error_{};
};

}  // namespace agentic_cmake::tool
