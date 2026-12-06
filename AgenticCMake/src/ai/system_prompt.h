#pragma once

#include <string>

namespace agentic_cmake::ai {

// The system prompt of the agent, in English and not translated: how the model edits the opened project with
// its tools.
const std::string& system_prompt();

}  // namespace agentic_cmake::ai
