#include "tool/apply_command.h"

#include <fstream>
#include <memory>
#include <ranges>
#include <sstream>
#include <system_error>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "tool/command_stack.h"
#include "tool/moved_paths.h"
#include "tool/written_targets.h"

namespace agentic_cmake::tool {

namespace {

namespace fs = std::filesystem;

using CreatedDirectories = std::vector<fs::path>;

std::string cannot_write(const fs::path& file) {
    return QCoreApplication::translate("ApplyCommand", "Cannot write %1")
        .arg(QString::fromStdString(file.generic_string()))
        .toStdString();
}

ReadFile disk_reader(const fs::path& folder) {
    return [folder](const std::string& path) -> std::optional<std::string> {
        std::ifstream stream{folder / path, std::ios::binary};
        if (!stream) {
            return std::nullopt;
        }
        std::ostringstream text;
        text << stream.rdbuf();
        return text.str();
    };
}

bool write_text(const fs::path& file, const std::string& text) {
    std::ofstream stream{file, std::ios::binary | std::ios::trunc};
    stream << text;
    stream.close();
    return !stream.fail();
}

// Creates the missing directories of `directory`, outermost first, and appends them to `created`.
bool create_directories(const fs::path& directory, CreatedDirectories& created) {
    std::vector<fs::path> missing;
    for (auto path = directory; !path.empty() && !fs::exists(path); path = path.parent_path()) {
        missing.push_back(path);
    }
    for (const auto& path : missing | std::views::reverse) {
        std::error_code error;
        if (!fs::create_directory(path, error)) {
            return false;
        }
        created.push_back(path);
    }
    return true;
}

// Writes back the old texts of `changes`, deletes the files they created, then the created directories left
// empty; gives the first file that cannot be written back.
std::expected<void, std::string> restore_changes(const fs::path& folder, const std::vector<FileChange>& changes,
                                                 const CreatedDirectories& created) {
    std::expected<void, std::string> result;
    for (const auto& change : changes) {
        const auto file = folder / change.path;
        std::error_code error;
        if (!change.old_text) {
            if (fs::is_regular_file(file, error)) {
                fs::remove(file, error);
            }
        } else if (!write_text(file, *change.old_text) && result) {
            result = std::unexpected{cannot_write(change.path)};
        }
    }
    for (const auto& directory : created | std::views::reverse) {
        std::error_code error;
        if (fs::is_empty(directory, error)) {
            fs::remove(directory, error);
        }
    }
    return result;
}

// Writes the new texts of `changes` and gives the directories created for them; when a file cannot be written,
// restores the files written before it and gives the error.
std::expected<CreatedDirectories, std::string> write_changes(const fs::path& folder,
                                                             const std::vector<FileChange>& changes) {
    CreatedDirectories created;
    for (auto written = changes.begin(); written != changes.end(); ++written) {
        const auto file = folder / written->path;
        if (!create_directories(file.parent_path(), created) || !write_text(file, written->new_text)) {
            (void)restore_changes(folder, {changes.begin(), std::next(written)}, created);
            return std::unexpected{cannot_write(written->path)};
        }
    }
    return created;
}

// Writes the moves, then the changes of `written`, and gives it with the deleted folders and the created
// directories; when a change cannot be written, the moves are undone and the error is given.
std::expected<ApplyCommand::Written, std::string> write_all(const fs::path& folder,
                                                            const ApplyCommand::Written& to_write) {
    auto written = to_write;
    auto deleted = write_moves(folder, written.moves);
    if (!deleted) {
        return std::unexpected{std::move(deleted.error())};
    }
    written.deleted = std::move(*deleted);
    auto created = write_changes(folder, written.changes);
    if (!created) {
        (void)undo_moves(folder, written.moves, written.deleted);
        return std::unexpected{std::move(created.error())};
    }
    written.created_directories = std::move(*created);
    return written;
}

// Undoes write_all: the old texts written back, then the moves undone; gives the first error.
std::expected<void, std::string> restore_all(const fs::path& folder, const ApplyCommand::Written& written) {
    auto restored = restore_changes(folder, written.changes, written.created_directories);
    auto moved_back = undo_moves(folder, written.moves, written.deleted);
    return restored ? moved_back : restored;
}

// The state once the pending edits are applied: the pending project, with the lines where its created targets
// were written, is the loaded one, with nothing pending.
EditSession::State applied_state(const EditSession::State& state) {
    const auto& folder = state.pending.source_folder;
    auto project = with_written_lines(state.pending.project, disk_reader(folder));
    return {.loaded = project, .pending = {.source_folder = folder, .project = project}};
}

}  // namespace

std::expected<void, std::string> apply_edits(EditSession& session, Reconfigure reconfigure, ErrorHandler on_error) {
    if (!session.has_pending_edits()) {
        return {};
    }
    const auto& folder = session.pending().source_folder;
    auto changes = project_changes(session.loaded(), session.pending(), disk_reader(folder));
    if (!changes) {
        return std::unexpected{std::move(changes.error())};
    }
    auto written = write_all(folder, {.moves = {.moves = session.pending().disk_moves,
                                                .removed_folders = removed_folders(session.loaded(), session.pending())},
                                      .changes = std::move(*changes)});
    if (!written) {
        return std::unexpected{std::move(written.error())};
    }
    auto command =
        std::make_unique<ApplyCommand>(session, std::move(*written), std::move(reconfigure), std::move(on_error));
    const auto& pushed = *command;
    session.stack().push(std::move(command));
    if (pushed.push_error()) {
        return std::unexpected{*pushed.push_error()};
    }
    return {};
}

ApplyCommand::ApplyCommand(EditSession& session, Written written, Reconfigure reconfigure, ErrorHandler on_error)
    : session_(session),
      written_(std::move(written)),
      reconfigure_(std::move(reconfigure)),
      on_error_(std::move(on_error)) {}

void ApplyCommand::redo() {
    if (!pushing_) {
        auto written = write_all(session_.pending().source_folder, written_);
        if (!written) {
            report(std::move(written.error()));
            return;
        }
        written_ = std::move(*written);
    }
    before_ = session_.state();
    session_.set_state(applied_state(before_));
    reconfigure();
    pushing_ = false;
}

// The edits are pending again before the reconfigure, whose reload may come at once.
void ApplyCommand::undo() {
    if (auto restored = restore_all(before_.pending.source_folder, written_); !restored) {
        report(std::move(restored.error()));
    }
    session_.set_state(before_);
    reconfigure();
}

std::string ApplyCommand::text() const {
    return QCoreApplication::translate("ApplyCommand", "Apply").toStdString();
}

void ApplyCommand::reconfigure() {
    if (auto reconfigured = reconfigure_(); !reconfigured) {
        report(std::move(reconfigured.error()));
    }
}

void ApplyCommand::report(std::string error) {
    if (pushing_) {
        push_error_ = std::move(error);
    } else if (on_error_) {
        on_error_(error);
    }
}

}  // namespace agentic_cmake::tool
