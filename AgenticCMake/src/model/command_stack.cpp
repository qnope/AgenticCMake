#include "model/command_stack.h"

#include <utility>

#include "model/command.h"

namespace agentic_cmake::model {

void CommandStack::push(std::unique_ptr<Command> command) {
    const State before = state();
    commands_.resize(done_count_);
    command->redo();
    commands_.push_back(std::move(command));
    done_count_ = commands_.size();
    notify_if_changed(before);
}

void CommandStack::undo() {
    if (!can_undo()) {
        return;
    }
    const State before = state();
    --done_count_;
    commands_[done_count_]->undo();
    notify_if_changed(before);
}

void CommandStack::redo() {
    if (!can_redo()) {
        return;
    }
    const State before = state();
    commands_[done_count_]->redo();
    ++done_count_;
    notify_if_changed(before);
}

void CommandStack::clear() {
    const State before = state();
    commands_.clear();
    done_count_ = 0;
    notify_if_changed(before);
}

bool CommandStack::can_undo() const {
    return done_count_ > 0;
}

bool CommandStack::can_redo() const {
    return done_count_ < commands_.size();
}

std::string CommandStack::undo_text() const {
    return can_undo() ? commands_[done_count_ - 1]->text() : std::string{};
}

std::string CommandStack::redo_text() const {
    return can_redo() ? commands_[done_count_]->text() : std::string{};
}

void CommandStack::add_listener(Listener listener) {
    listeners_.push_back(std::move(listener));
}

CommandStack::State CommandStack::state() const {
    return State{.can_undo = can_undo(), .can_redo = can_redo(), .undo_text = undo_text(), .redo_text = redo_text()};
}

void CommandStack::notify_if_changed(const State& before) const {
    if (state() == before) {
        return;
    }
    // A listener may add listeners: the copy is not changed while it is notified.
    const auto listeners = listeners_;
    for (const auto& listener : listeners) {
        listener();
    }
}

}  // namespace agentic_cmake::model
