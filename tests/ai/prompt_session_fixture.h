#pragma once

#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../tool/project_tools_test_helpers.h"
#include "ai/chat.h"
#include "ai/mock_provider.h"
#include "ai/prompt_session.h"
#include "ai/tool_catalog.h"
#include "settings/provider_config.h"
#include "tool/project_tools.h"

// A prompt session on the project tools of the sample project, with a fake environment and a factory that makes
// the mock provider of the test.

namespace agentic_cmake::prompt_session_fixture {

using Variables = std::map<std::string, std::string, std::less<>>;

inline const settings::ProviderConfig Config{
    .api_key = "secret", .base_url = "https://api.example.com/v1", .model = "model-1"};

inline Variables all_variables() {
    return {{"AGENTIC_CMAKE_API_KEY", Config.api_key},
            {"AGENTIC_CMAKE_API_URL", Config.base_url},
            {"AGENTIC_CMAKE_API_MODEL", Config.model}};
}

// The 42 tools, built once for the whole executable.
inline const ai::ToolCatalog& catalog() {
    static const ai::ToolCatalog built;
    return built;
}

// The arguments of add_source that add other.cpp to the target app.
inline const std::string AddOtherSource = R"({"target":"app","path":"other.cpp"})";

inline ai::ToolCall tool_call(const std::string& id, const std::string& name, const std::string& arguments) {
    return ai::ToolCall{.id = id, .name = name, .arguments = arguments};
}

inline ai::ChatReply calls_reply(std::vector<ai::ToolCall> calls) { return ai::ChatReply{.tool_calls = std::move(calls)}; }

inline ai::ChatReply text_reply(const std::string& text) { return ai::ChatReply{.text = text}; }

class PromptSessionTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { (void)catalog(); }

    void load(const std::filesystem::path& source_folder = "/demo") {
        tools.loaded({.project = tool::project_tools_test::sample_project(),
                      .source_folder = source_folder,
                      .cache_entries = tool::project_tools_test::sample_entries()});
    }

    // The provider of the next prompts replies these results, in order.
    void script(std::vector<ai::ChatResult> results) { provider = std::make_shared<ai::MockProvider>(std::move(results)); }

    [[nodiscard]] std::optional<std::string> variable(std::string_view name) const {
        const auto found = variables.find(name);
        return found == variables.end() ? std::nullopt : std::optional{found->second};
    }

    // The reconfigure of the app: it starts a load, which the test ends with session.load_ended.
    tool::ProjectToolsCallbacks callbacks() {
        return {.reconfigure = [this](const std::vector<cmake::CacheEntry>&) -> std::expected<void, std::string> {
                    ++reconfigures;
                    session.load_started();
                    return {};
                },
                .presets_changed = [] {},
                .error = [](const std::string&) {}};
    }

    Variables variables = all_variables();
    std::vector<settings::ProviderConfig> made_with;
    std::shared_ptr<ai::MockProvider> provider = std::make_shared<ai::MockProvider>();
    int reconfigures = 0;
    tool::project_tools_test::MemoryPresets files;
    tool::ProjectTools tools{callbacks(), files.factory()};
    ai::PromptSession session{tools, catalog(),
                              [this](const settings::ProviderConfig& config) {
                                  made_with.push_back(config);
                                  return provider;
                              },
                              [this](std::string_view name) { return variable(name); }};
};

}  // namespace agentic_cmake::prompt_session_fixture
