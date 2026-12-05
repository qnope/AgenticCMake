#pragma once

#include <string>

namespace agentic_cmake::model {

// An edit of the app, done by redo and taken back by undo, pushed on a CommandStack.
class Command {
public:
    Command() = default;
    Command(const Command&) = delete;
    Command& operator=(const Command&) = delete;
    Command(Command&&) = delete;
    Command& operator=(Command&&) = delete;
    virtual ~Command() = default;

    virtual void redo() = 0;
    virtual void undo() = 0;
    // The name of the edit, shown in the Undo and Redo actions.
    virtual std::string text() const = 0;
};

}  // namespace agentic_cmake::model
