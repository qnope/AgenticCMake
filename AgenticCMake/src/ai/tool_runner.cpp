#include "ai/tool_runner.h"

#include <utility>

namespace agentic_cmake::ai {

namespace {

ToolRunner::Result after_load(ToolRunner::Result result, const ToolRunner::LoadOutcome& outcome) {
    if (!outcome) {
        return std::unexpected{outcome.error()};
    }
    return result;
}

}  // namespace

void ToolRunner::run(const Call& call, ResultCallback on_result) {
    in_call_ = true;
    load_started_in_call_ = false;
    load_ended_in_call_.reset();
    Result result = call();
    in_call_ = false;

    if (!load_started_in_call_) {
        on_result(std::move(result));
    } else if (load_ended_in_call_) {
        on_result(after_load(std::move(result), *load_ended_in_call_));
    } else {
        pending_ = PendingResult{.result = std::move(result), .on_result = std::move(on_result)};
    }
}

void ToolRunner::load_started() {
    if (in_call_) {
        load_started_in_call_ = true;
    }
}

void ToolRunner::load_ended(const LoadOutcome& outcome) {
    if (in_call_) {
        if (load_started_in_call_) {
            load_ended_in_call_ = outcome;
        }
        return;
    }
    if (!pending_) {
        return;
    }
    PendingResult pending = std::move(*pending_);
    pending_.reset();
    pending.on_result(after_load(std::move(pending.result), outcome));
}

}  // namespace agentic_cmake::ai
