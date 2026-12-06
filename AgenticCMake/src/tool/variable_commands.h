#pragma once

#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "tool/command.h"
#include "tool/fwd_decls.h"
#include "tool/variable_editing.h"

namespace agentic_cmake::tool {

// The edit of one cache variable: redo sets the new value, undo gives back the old one.
class SetVariableCommand : public Command {
public:
    SetVariableCommand(VariableEditing& editing, std::string name, std::string old_value, std::string new_value);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    VariableEditing& editing_;
    std::string name_;
    std::string old_value_;
    std::string new_value_;
};

// "Configure": redo reconfigures with the changes; undo reconfigures with the values before
// them and makes the changes pending again.
class ConfigureVariablesCommand : public Command {
public:
    ConfigureVariablesCommand(VariableEditing& editing, std::vector<cmake::CacheEntry> changes,
                              std::vector<cmake::CacheEntry> before, VariableEditing::ConfigureFunction run);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    VariableEditing& editing_;
    std::vector<cmake::CacheEntry> changes_;
    std::vector<cmake::CacheEntry> before_;
    VariableEditing::ConfigureFunction run_;
    int pending_edits_ = 0;
};

}  // namespace agentic_cmake::tool
