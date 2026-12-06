#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>

#include "ai/fwd_decls.h"

// The JSON of the chat completions API of OpenAI, also taken by the OpenAI compatibility layer of
// Claude and of other providers. No network here: only the bodies and the endpoint.

namespace agentic_cmake::ai {

// The body of `POST /chat/completions` for the request, with the given model; it sets no sampling,
// tool choice or streaming field, so the provider keeps its defaults.
nlohmann::json openai_request_body(const ChatRequest& request, const std::string& model);

// The reply in a response body of HTTP status http_status; an error `HTTP <status>[: <message>]`
// when the status is not 200, or `Malformed response of the provider` when the body has no choice.
ChatResult read_openai_response(int http_status, std::string_view body);

// The URL of the chat completions API under the base URL, like `https://api.openai.com/v1`.
std::string openai_endpoint(std::string_view base_url);

}  // namespace agentic_cmake::ai
