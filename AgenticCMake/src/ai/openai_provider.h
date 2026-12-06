#pragma once

#include <chrono>
#include <map>
#include <memory>

#include "ai/fwd_decls.h"
#include "ai/large_language_model_provider.h"
#include "settings/provider_config.h"

namespace agentic_cmake::ai {

// The provider of an OpenAI-compatible HTTP API: each request is one `POST <base URL>/chat/completions`
// with the key of the configuration as a bearer token. The reply comes in the Qt event loop, so send
// never calls the callback before it returns.
class OpenAiProvider final : public LargeLanguageModelProvider {
public:
    static constexpr std::chrono::milliseconds DefaultTimeout = std::chrono::seconds{120};

    explicit OpenAiProvider(settings::ProviderConfig config, std::chrono::milliseconds timeout = DefaultTimeout);
    ~OpenAiProvider() override;

    RequestId send(const ChatRequest& request, ReplyCallback callback) override;
    void cancel(RequestId id) override;

private:
    void finish(RequestId id, QNetworkReply* reply, const ReplyCallback& callback);

    settings::ProviderConfig config_;
    std::chrono::milliseconds timeout_;
    std::unique_ptr<QNetworkAccessManager> manager_;
    std::map<RequestId, QNetworkReply*> pending_;  // owned by manager_
    RequestId next_id_ = 1;
};

}  // namespace agentic_cmake::ai
