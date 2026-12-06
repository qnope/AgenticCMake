#include <chrono>
#include <cstdint>
#include <expected>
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

#include <QEventLoop>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include "../ai/prompt_session_fixture.h"
#include "ai/chat.h"
#include "ai/transcript.h"
#include "gui/main_window.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using namespace agentic_cmake::prompt_session_fixture;
using namespace std::chrono_literals;

namespace {

// A server on 127.0.0.1 that keeps the first line of each request it gets and answers it with a completion.
class CompletionServer {
public:
    CompletionServer() {
        server_.listen(QHostAddress::LocalHost);
        QObject::connect(&server_, &QTcpServer::newConnection, [this] { accept(server_.nextPendingConnection()); });
    }

    [[nodiscard]] std::string base_url() const {
        return "http://127.0.0.1:" + std::to_string(server_.serverPort()) + "/v1";
    }

    [[nodiscard]] const std::vector<std::string>& request_lines() const { return request_lines_; }

private:
    void accept(QTcpSocket* socket) {
        auto data = std::make_shared<std::string>();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, data] {
            *data += socket->readAll().toStdString();
            if (data->find("\r\n\r\n") == std::string::npos) {
                return;
            }
            request_lines_.push_back(data->substr(0, data->find("\r\n")));
            const std::string body = R"({"choices": [{"message": {"role": "assistant", "content": "Done"}}]})";
            const auto answer = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                                std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
            socket->write(answer.data(), static_cast<std::int64_t>(answer.size()));
            socket->disconnectFromHost();
        });
    }

    QTcpServer server_;
    std::vector<std::string> request_lines_;
};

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

ai::ChatMessage tool_message(const std::string& id, const std::string& content) {
    return ai::ChatMessage{.role = ai::Role::Tool, .content = content, .tool_call_id = id};
}

// A prompt session whose tools start each load through the load wiring of the main window.
class PromptLoadWiring : public ::testing::Test {
protected:
    static void SetUpTestSuite() { (void)catalog(); }

    PromptLoadWiring() {
        tools.loaded({.project = tool::project_tools_test::sample_project(),
                      .source_folder = "/demo",
                      .cache_entries = tool::project_tools_test::sample_entries()});
    }

    tool::ProjectToolsCallbacks callbacks() {
        return {.reconfigure = [this](const std::vector<cmake::CacheEntry>&) -> std::expected<void, std::string> {
                    start_load(session, [this] { ++loads; });
                    return {};
                },
                .presets_changed = [] {},
                .error = [](const std::string&) {}};
    }

    // A prompt whose reply sets a variable, then configures it, which starts a load.
    void prompt_configure() {
        provider = std::make_shared<ai::MockProvider>(std::vector<ai::ChatResult>{
            calls_reply({tool_call("1", "set_variable", R"({"name":"CMAKE_BUILD_TYPE","value":"Release"})"),
                         tool_call("2", "configure_variables", "{}")}),
            text_reply("Configured")});
        session.send_prompt("Configure in Release");
    }

    std::shared_ptr<ai::MockProvider> provider = std::make_shared<ai::MockProvider>();
    int loads = 0;
    tool::project_tools_test::MemoryPresets files;
    tool::ProjectTools tools{callbacks(), files.factory()};
    ai::PromptSession session{tools, catalog(), [this](const settings::ProviderConfig&) { return provider; },
                              [](std::string_view name) -> std::optional<std::string> {
                                  const auto variables = all_variables();
                                  const auto found = variables.find(name);
                                  return found == variables.end() ? std::nullopt : std::optional{found->second};
                              }};
};

const LoadResult Loaded{loader::SourcedProject{}};

}  // namespace

// B107
TEST(PromptProviderFactory, MakesAProviderThatPostsToTheChatCompletionsOfTheApiUrl) {
    CompletionServer server;
    const auto provider = prompt_provider_factory()(
        settings::ProviderConfig{.api_key = "k", .base_url = server.base_url(), .model = "gpt-test"});
    std::optional<ai::ChatResult> result;

    provider->send(ai::ChatRequest{.messages = {{.role = ai::Role::User, .content = "Hi"}}},
                   [&](ai::ChatResult reply) { result = std::move(reply); });
    run_until([&] { return result.has_value(); }, 5s);

    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(result->has_value()) << result->error();
    EXPECT_EQ((*result)->text, "Done");
    EXPECT_EQ(server.request_lines(), (std::vector<std::string>{"POST /v1/chat/completions HTTP/1.1"}));
}

// B109
TEST_F(PromptLoadWiring, AToolCallThatStartsALoadGetsItsResultOnlyWhenTheLoadEnded) {
    prompt_configure();

    EXPECT_EQ(loads, 1);
    EXPECT_EQ(provider->requests().size(), 1U);

    end_load(session, tool::LoadKind::Reconfigure, Loaded);

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("2", "OK"));
}

// B109
TEST_F(PromptLoadWiring, AFailedLoadGivesItsErrorToTheToolCall) {
    prompt_configure();

    end_load(session, tool::LoadKind::Reconfigure, LoadResult{std::unexpect, "CMake Error at CMakeLists.txt:4"});

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("2", "Error: CMake Error at CMakeLists.txt:4"));
}

// B109
TEST_F(PromptLoadWiring, AProjectOpenedStartsANewConversation) {
    provider = std::make_shared<ai::MockProvider>(std::vector<ai::ChatResult>{text_reply("Hello")});
    session.send_prompt("Hi");

    end_load(session, tool::LoadKind::Open, Loaded);

    EXPECT_TRUE(session.transcript().entries().empty());
}

// B109
TEST_F(PromptLoadWiring, AProjectThatCouldNotBeOpenedKeepsTheConversation) {
    provider = std::make_shared<ai::MockProvider>(std::vector<ai::ChatResult>{text_reply("Hello")});
    session.send_prompt("Hi");

    end_load(session, tool::LoadKind::Open, LoadResult{std::unexpect, "No CMakeLists.txt"});

    EXPECT_EQ(session.transcript().entries(),
              (std::vector<ai::TranscriptEntry>{{.kind = ai::EntryKind::Prompt, .text = "Hi"},
                                                {.kind = ai::EntryKind::Reply, .text = "Hello"}}));
}
