#pragma once

#include <expected>
#include <functional>
#include <optional>
#include <string>

#include "ai/fwd_decls.h"

namespace agentic_cmake::ai {

// Runs the calls of the tools. It gives the result of a call at once, or, when the call started a load of the
// project (the reconfigure of apply, configure_variables, undo or redo), only when this load ended.
class ToolRunner {
public:
    // The result text of a tool, or its refusal.
    using Result = std::expected<std::string, std::string>;
    using Call = std::function<Result()>;
    using ResultCallback = std::function<void(Result)>;
    // Nothing when the load succeeded, else its error.
    using LoadOutcome = std::expected<void, std::string>;

    // Runs the call and gives its result to on_result, once.
    void run(const Call& call, ResultCallback on_result);
    // The load of the project started.
    void load_started();
    // The load of the project ended; a load started by a call gives the result of this call.
    void load_ended(const LoadOutcome& outcome);

private:
    struct PendingResult {
        Result result;
        ResultCallback on_result;
    };

    bool in_call_ = false;
    bool load_started_in_call_ = false;
    std::optional<LoadOutcome> load_ended_in_call_;
    std::optional<PendingResult> pending_;
};

}  // namespace agentic_cmake::ai
