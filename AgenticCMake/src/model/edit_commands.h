#pragma once

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include "model/command.h"
#include "model/fwd_decls.h"
#include "model/project.h"
#include "model/project_edits.h"

namespace agentic_cmake::model {

// The loaded project, the pending project its edits make, and the edits pushed on the command stack of the
// project. The stack may also hold other commands (variable edits); it must outlive the session.
class EditSession {
public:
    using Listener = std::function<void()>;
    // An edit of the pending project (project_edits.h, target_structure_edits.h).
    using Edit = std::function<EditResult(const PendingProject&)>;

    // The state that an edit or an Apply changes, and that its undo gives back.
    struct State {
        Project loaded{};
        PendingProject pending{};
        // The number of done edits since the last Apply: the ones "Cancel" undoes.
        int pending_edits = 0;
    };

    // `pending` is the loaded project with no edit yet.
    EditSession(CommandStack& stack, PendingProject pending);
    EditSession(const EditSession&) = delete;
    EditSession& operator=(const EditSession&) = delete;
    EditSession(EditSession&&) = delete;
    EditSession& operator=(EditSession&&) = delete;
    ~EditSession();

    [[nodiscard]] const Project& loaded() const { return state_.loaded; }
    [[nodiscard]] const PendingProject& pending() const { return state_.pending; }
    [[nodiscard]] bool has_pending_edits() const { return state_.pending_edits > 0; }
    [[nodiscard]] CommandStack& stack() const { return stack_; }

    // Pushes the edit named `text` and applies it to the pending project; a refused edit pushes nothing and
    // gives its error message.
    std::expected<void, std::string> push_edit(std::string text, const Edit& edit);
    // Undoes the edits pushed since the last Apply; they stay on the redo side.
    void cancel();
    // Called each time the pending project changes.
    void add_listener(Listener listener);
    // Called when the session is destroyed, while it still lives.
    void add_end_listener(Listener listener);

    // Used by the commands: the current state, and its replacement.
    [[nodiscard]] const State& state() const { return state_; }
    void set_state(State state);

private:
    CommandStack& stack_;
    State state_;
    std::vector<Listener> listeners_;
    std::vector<Listener> end_listeners_;
};

// An edit of the pending project: redo gives the pending project after it, undo the one before it.
class EditCommand : public Command {
public:
    EditCommand(EditSession& session, std::string text, PendingProject before, PendingProject after);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    EditSession& session_;
    std::string text_;
    PendingProject before_;
    PendingProject after_;
};

}  // namespace agentic_cmake::model
