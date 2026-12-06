#include <cctype>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Recent libc++ names std::saturate_cast std::saturating_cast, but Qt 6.10's
// q26numeric.h still uses the old name when this macro is set (the QtNetwork
// headers include it): unset it so that Qt uses its own fallback instead.
#include <numeric>
#include <version>
#if defined(_LIBCPP_VERSION) && defined(__cpp_lib_saturation_arithmetic)
#undef __cpp_lib_saturation_arithmetic
#endif

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <QEventLoop>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include "ai/chat.h"
#include "ai/openai_format.h"
#include "ai/openai_provider.h"
#include "settings/provider_config.h"

using namespace agentic_cmake;
using namespace std::chrono_literals;
using ai::ChatMessage;
using ai::ChatReply;
using ai::ChatRequest;
using ai::ChatResult;
using ai::Role;
using ai::ToolCall;
using nlohmann::json;

namespace {

// One HTTP request as the server got it; header names are in lower case.
struct ReceivedRequest {
    std::string method{};
    std::string path{};
    std::map<std::string, std::string> headers{};
    std::string body{};
};

std::string lower(std::string text) {
    for (auto& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

// The request in `data`, or nothing while its head or its body is not complete.
std::optional<ReceivedRequest> parse_request(const std::string& data) {
    const auto head_end = data.find("\r\n\r\n");
    if (head_end == std::string::npos) {
        return std::nullopt;
    }
    ReceivedRequest request;
    const auto first_line_end = data.find("\r\n");
    const auto first_space = data.find(' ');
    request.method = data.substr(0, first_space);
    request.path = data.substr(first_space + 1, data.find(' ', first_space + 1) - first_space - 1);
    for (auto line_start = first_line_end + 2; line_start < head_end;) {
        const auto line_end = data.find("\r\n", line_start);
        const auto line = data.substr(line_start, line_end - line_start);
        const auto colon = line.find(':');
        request.headers[lower(line.substr(0, colon))] = line.substr(line.find_first_not_of(' ', colon + 1));
        line_start = line_end + 2;
    }
    const auto length = std::stoul(request.headers.contains("content-length") ? request.headers["content-length"] : "0");
    if (data.size() < head_end + 4 + length) {
        return std::nullopt;
    }
    request.body = data.substr(head_end + 4, length);
    return request;
}

// A server on 127.0.0.1 that answers each complete request with `response` (nothing when empty)
// and keeps every request it got. It runs in the event loop of the test that waits.
class TestServer {
public:
    explicit TestServer(std::string response) : response_{std::move(response)} {
        server_.listen(QHostAddress::LocalHost);
        QObject::connect(&server_, &QTcpServer::newConnection, [this] { accept(server_.nextPendingConnection()); });
    }

    std::string base_url() const { return "http://127.0.0.1:" + std::to_string(server_.serverPort()) + "/v1"; }

    const std::vector<ReceivedRequest>& requests() const { return requests_; }

private:
    void accept(QTcpSocket* socket) {
        auto data = std::make_shared<std::string>();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, data] {
            *data += socket->readAll().toStdString();
            auto request = parse_request(*data);
            if (!request) {
                return;
            }
            requests_.push_back(std::move(*request));
            if (!response_.empty()) {
                socket->write(response_.data(), static_cast<std::int64_t>(response_.size()));
                socket->disconnectFromHost();
            }
        });
    }

    QTcpServer server_;
    std::string response_;
    std::vector<ReceivedRequest> requests_;
};

std::string http_answer(const std::string& status, const std::string& body) {
    return "HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " +
           std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
}

const std::string Completion =
    R"({"choices": [{"message": {"role": "assistant", "content": "Done: app links core."}}]})";

settings::ProviderConfig config_for(const std::string& base_url) {
    return settings::ProviderConfig{.api_key = "k", .base_url = base_url, .model = "gpt-test"};
}

ChatRequest conversation_with_tool_calls() {
    const ToolCall first{.id = "call_1", .name = "add_target", .arguments = R"({"name":"app"})"};
    const ToolCall second{.id = "call_2", .name = "link", .arguments = R"({"from":"app","to":"core"})"};
    return ChatRequest{.messages = {
                           ChatMessage{.role = Role::System, .content = "You edit CMake projects."},
                           ChatMessage{.role = Role::User, .content = "Add an app linked to core."},
                           ChatMessage{.role = Role::Assistant, .tool_calls = {first, second}},
                           ChatMessage{.role = Role::Tool, .content = "Target app added", .tool_call_id = "call_1"},
                           ChatMessage{.role = Role::Tool, .content = "app links core", .tool_call_id = "call_2"},
                       }};
}

// Runs the event loop until `done` is true, or for at most `limit`.
template <typename Condition>
void run_until(Condition done, std::chrono::milliseconds limit) {
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (done()) {
            loop.quit();
        }
    });
    poll.start(1);
    QTimer::singleShot(limit, &loop, &QEventLoop::quit);
    loop.exec();
}

// The result of sending `request` with `provider`, or nothing when no callback came within 5 s.
std::optional<ChatResult> send_and_wait(ai::OpenAiProvider& provider, const ChatRequest& request) {
    std::optional<ChatResult> result;
    provider.send(request, [&](ChatResult r) { result = std::move(r); });
    run_until([&] { return result.has_value(); }, 5s);
    return result;
}

bool names(const std::string& error, const std::string& part) { return error.find(part) != std::string::npos; }

}  // namespace

TEST(OpenAiProvider, OkAnswerGivesTheReplyOfTheCompletion) {
    TestServer server{http_answer("200 OK", Completion)};
    ai::OpenAiProvider provider{config_for(server.base_url())};

    const auto result = send_and_wait(provider, conversation_with_tool_calls());

    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(result->has_value()) << result->error();
    EXPECT_EQ(**result, (ChatReply{.text = "Done: app links core."}));
}

TEST(OpenAiProvider, SendsOnePostWithTheKeyAndTheBodyOfTheRequest) {
    TestServer server{http_answer("200 OK", Completion)};
    ai::OpenAiProvider provider{config_for(server.base_url())};

    const auto result = send_and_wait(provider, conversation_with_tool_calls());

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(server.requests().size(), 1u);
    const auto& request = server.requests().front();
    EXPECT_EQ(request.method, "POST");
    EXPECT_EQ(request.path, "/v1/chat/completions");
    EXPECT_EQ(request.headers.at("authorization"), "Bearer k");
    EXPECT_EQ(request.headers.at("content-type"), "application/json");
    EXPECT_EQ(json::parse(request.body), ai::openai_request_body(conversation_with_tool_calls(), "gpt-test"));
}

TEST(OpenAiProvider, UnauthorizedAnswerGivesTheHttpError) {
    TestServer server{http_answer("401 Unauthorized", R"({"error": {"message": "Invalid API key"}})")};
    ai::OpenAiProvider provider{config_for(server.base_url())};

    const auto result = send_and_wait(provider, conversation_with_tool_calls());

    ASSERT_TRUE(result.has_value());
    ASSERT_FALSE(result->has_value());
    EXPECT_EQ(result->error(), "HTTP 401: Invalid API key");
}

TEST(OpenAiProvider, UrlWhereNoServerListensGivesAnErrorThatNamesTheUrl) {
    std::string base_url;
    {
        TestServer closed{""};
        base_url = closed.base_url();
    }
    ai::OpenAiProvider provider{config_for(base_url)};

    const auto result = send_and_wait(provider, conversation_with_tool_calls());

    ASSERT_TRUE(result.has_value());
    ASSERT_FALSE(result->has_value());
    EXPECT_TRUE(names(result->error(), base_url + "/chat/completions")) << result->error();
}

TEST(OpenAiProvider, ServerThatDoesNotAnswerInTimeGivesTheTimeoutError) {
    TestServer server{""};
    ai::OpenAiProvider provider{config_for(server.base_url()), 100ms};

    const auto result = send_and_wait(provider, conversation_with_tool_calls());

    ASSERT_TRUE(result.has_value());
    ASSERT_FALSE(result->has_value());
    EXPECT_EQ(result->error(), "The provider did not answer in time");
}

TEST(OpenAiProvider, CancelledRequestNeverCallsItsCallback) {
    TestServer server{""};
    ai::OpenAiProvider provider{config_for(server.base_url()), 100ms};
    bool called = false;

    const auto id = provider.send(conversation_with_tool_calls(), [&](ChatResult) { called = true; });
    run_until([&] { return !server.requests().empty(); }, 5s);
    ASSERT_EQ(server.requests().size(), 1u);
    provider.cancel(id);
    run_until([] { return false; }, 300ms);

    EXPECT_FALSE(called);
}
