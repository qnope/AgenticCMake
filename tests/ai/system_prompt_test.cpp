#include <gtest/gtest.h>

#include <string>

#include "ai/system_prompt.h"

using agentic_cmake::ai::system_prompt;

// B94
TEST(SystemPrompt, SaysThatTheEditsStayPendingUntilApply) {
    EXPECT_NE(system_prompt().find("stays pending until `apply`"), std::string::npos);
}

// B94
TEST(SystemPrompt, SaysThatApplyAndConfigureVariablesAreCalledOnlyWhenTheUserAsks) {
    const auto& prompt = system_prompt();

    EXPECT_NE(prompt.find("Call `apply` only when the user asks to apply"), std::string::npos);
    EXPECT_NE(prompt.find("Call `configure_variables` only when the user asks to configure"), std::string::npos);
}
