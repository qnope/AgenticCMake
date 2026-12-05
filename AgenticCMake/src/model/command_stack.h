#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The undo stack of the project: every edit goes through push, undo and redo.
// The listeners are called once each time can_undo, can_redo, undo_text or redo_text changes.
class CommandStack {
public:
    using Listener = std::function<void()>;

    // Runs redo of the command once and makes it the next undo; the undone commands are dropped.
    void push(std::unique_ptr<Command> command);
    // Runs undo of the last done command, if any.
    void undo();
    // Runs redo of the last undone command, if any.
    void redo();
    // Drops every command, without running any.
    void clear();

    bool can_undo() const;
    bool can_redo() const;
    // The text of the next command to undo or redo, empty when there is none.
    std::string undo_text() const;
    std::string redo_text() const;

    void add_listener(Listener listener);

private:
    struct State {
        bool can_undo = false;
        bool can_redo = false;
        std::string undo_text;
        std::string redo_text;

        bool operator==(const State&) const = default;
    };

    State state() const;
    void notify_if_changed(const State& before) const;

    std::vector<std::unique_ptr<Command>> commands_;
    // The number of done commands: commands_[done_count_ - 1] is the next undo, commands_[done_count_] the next redo.
    std::size_t done_count_ = 0;
    std::vector<Listener> listeners_;
};

}  // namespace agentic_cmake::model
