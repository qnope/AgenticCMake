#pragma once

#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "model/command.h"
#include "model/variables_model.h"

namespace agentic_cmake::model {

// The edit of one cache variable: redo sets the new value, undo gives back the old one.
class SetVariableCommand : public Command {
public:
    SetVariableCommand(VariablesModel& model, std::string name, std::string old_value, std::string new_value);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    VariablesModel& model_;
    std::string name_;
    std::string old_value_;
    std::string new_value_;
};

// "Configure": redo reconfigures with the changes; undo reconfigures with the values before
// them and makes the changes pending again.
class ConfigureVariablesCommand : public Command {
public:
    ConfigureVariablesCommand(VariablesModel& model, std::vector<cmake::CacheEntry> changes,
                              std::vector<cmake::CacheEntry> before, VariablesModel::ConfigureFunction run);

    void redo() override;
    void undo() override;
    std::string text() const override;

private:
    VariablesModel& model_;
    std::vector<cmake::CacheEntry> changes_;
    std::vector<cmake::CacheEntry> before_;
    VariablesModel::ConfigureFunction run_;
    int pending_edits_ = 0;
};

}  // namespace agentic_cmake::model
