#pragma once

#include "ai/fwd_decls.h"

namespace agentic_cmake::ai {

// A large language model that answers chat requests, asynchronously: send gives the reply, or the
// error, to the callback, once; cancel makes sure the callback of this request is never called.
class LargeLanguageModelProvider {
public:
    LargeLanguageModelProvider() = default;
    LargeLanguageModelProvider(const LargeLanguageModelProvider&) = delete;
    LargeLanguageModelProvider& operator=(const LargeLanguageModelProvider&) = delete;
    LargeLanguageModelProvider(LargeLanguageModelProvider&&) = delete;
    LargeLanguageModelProvider& operator=(LargeLanguageModelProvider&&) = delete;
    virtual ~LargeLanguageModelProvider() = default;

    // Sends the request; the id names it for cancel. A provider may call the callback before send
    // returns.
    virtual RequestId send(const ChatRequest& request, ReplyCallback callback) = 0;
    // Cancels the request if its callback is not called yet; an unknown or finished id does nothing.
    virtual void cancel(RequestId id) = 0;
};

}  // namespace agentic_cmake::ai
