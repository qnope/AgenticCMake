#include "model/edit_commands.h"

#include <memory>
#include <utility>

#include "model/command_stack.h"

namespace agentic_cmake::model {

EditSession::EditSession(CommandStack& stack, PendingProject pending)
    : stack_(stack), state_{.loaded = pending.project, .pending = std::move(pending)} {}

std::expected<void, std::string> EditSession::push_edit(std::string text, const Edit& edit) {
    auto edited = edit(state_.pending);
    if (!edited) {
        return std::unexpected{std::move(edited.error())};
    }
    stack_.push(std::make_unique<EditCommand>(*this, std::move(text), state_.pending, std::move(*edited)));
    return {};
}

void EditSession::cancel() {
    while (has_pending_edits() && stack_.can_undo()) {
        stack_.undo();
    }
}

EditSession::~EditSession() {
    const auto listeners = end_listeners_;
    for (const auto& listener : listeners) {
        listener();
    }
}

void EditSession::add_listener(Listener listener) { listeners_.push_back(std::move(listener)); }

void EditSession::add_end_listener(Listener listener) { end_listeners_.push_back(std::move(listener)); }

// A listener may add listeners: the copy is not changed while it is notified.
void EditSession::set_state(State state) {
    state_ = std::move(state);
    const auto listeners = listeners_;
    for (const auto& listener : listeners) {
        listener();
    }
}

EditCommand::EditCommand(EditSession& session, std::string text, PendingProject before, PendingProject after)
    : session_(session), text_(std::move(text)), before_(std::move(before)), after_(std::move(after)) {}

void EditCommand::redo() {
    auto state = session_.state();
    state.pending = after_;
    ++state.pending_edits;
    session_.set_state(std::move(state));
}

void EditCommand::undo() {
    auto state = session_.state();
    state.pending = before_;
    --state.pending_edits;
    session_.set_state(std::move(state));
}

std::string EditCommand::text() const { return text_; }

}  // namespace agentic_cmake::model
