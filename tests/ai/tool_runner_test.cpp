#include <gtest/gtest.h>

#include <expected>
#include <string>
#include <vector>

#include "ai/tool_runner.h"

using namespace agentic_cmake;
using ai::ToolRunner;

namespace {

// Keeps every result that the runner gives.
struct GivenResults {
    std::vector<ToolRunner::Result> results;

    ToolRunner::ResultCallback callback() {
        return [this](ToolRunner::Result result) { results.push_back(std::move(result)); };
    }
};

ToolRunner::Call call_giving(std::string text) {
    return [text = std::move(text)]() -> ToolRunner::Result { return text; };
}

// A call that starts a load of the project, as the reconfigure of apply does.
ToolRunner::Call call_starting_a_load(ToolRunner& runner, std::string text) {
    return [&runner, text = std::move(text)]() -> ToolRunner::Result {
        runner.load_started();
        return text;
    };
}

}  // namespace

TEST(ToolRunner, GivesTheResultAtOnceWhenTheCallStartsNoLoad) {
    ToolRunner runner;
    GivenResults given;

    runner.run(call_giving("OK"), given.callback());

    ASSERT_EQ(given.results.size(), 1U);
    EXPECT_EQ(given.results[0], ToolRunner::Result{"OK"});
}

TEST(ToolRunner, GivesARefusalAtOnceWhenTheCallStartsNoLoad) {
    ToolRunner runner;
    GivenResults given;

    runner.run([] -> ToolRunner::Result { return std::unexpected{std::string{"Nothing to undo"}}; },
               given.callback());

    ASSERT_EQ(given.results.size(), 1U);
    EXPECT_EQ(given.results[0], ToolRunner::Result{std::unexpected{std::string{"Nothing to undo"}}});
}

TEST(ToolRunner, GivesTheResultOnlyWhenTheLoadStartedByTheCallSucceeded) {
    ToolRunner runner;
    GivenResults given;

    runner.run(call_starting_a_load(runner, "OK"), given.callback());
    EXPECT_TRUE(given.results.empty());

    runner.load_ended({});

    ASSERT_EQ(given.results.size(), 1U);
    EXPECT_EQ(given.results[0], ToolRunner::Result{"OK"});
}

TEST(ToolRunner, GivesARefusalWithTheErrorWhenTheLoadStartedByTheCallFailed) {
    ToolRunner runner;
    GivenResults given;

    runner.run(call_starting_a_load(runner, "OK"), given.callback());
    EXPECT_TRUE(given.results.empty());

    runner.load_ended(std::unexpected{std::string{"CMake Error at CMakeLists.txt:3"}});

    ASSERT_EQ(given.results.size(), 1U);
    EXPECT_EQ(given.results[0], ToolRunner::Result{std::unexpected{std::string{"CMake Error at CMakeLists.txt:3"}}});
}

TEST(ToolRunner, GivesTheResultOnceWhenTheLoadEndsDuringTheCall) {
    ToolRunner runner;
    GivenResults given;

    runner.run(
        [&runner] -> ToolRunner::Result {
            runner.load_started();
            runner.load_ended(std::unexpected{std::string{"CMake Error"}});
            return "OK";
        },
        given.callback());

    ASSERT_EQ(given.results.size(), 1U);
    EXPECT_EQ(given.results[0], ToolRunner::Result{std::unexpected{std::string{"CMake Error"}}});
    runner.load_ended({});
    EXPECT_EQ(given.results.size(), 1U);
}

TEST(ToolRunner, GivesTheResultOnlyOnceWhenALaterLoadEnds) {
    ToolRunner runner;
    GivenResults given;
    runner.run(call_starting_a_load(runner, "OK"), given.callback());
    runner.load_ended({});

    runner.load_started();
    runner.load_ended(std::unexpected{std::string{"CMake Error"}});

    EXPECT_EQ(given.results.size(), 1U);
}

TEST(ToolRunner, GivesNothingForALoadOutsideACall) {
    ToolRunner runner;
    GivenResults given;
    runner.run(call_giving("OK"), given.callback());

    runner.load_started();
    runner.load_ended({});
    runner.load_started();
    runner.load_ended(std::unexpected{std::string{"CMake Error"}});

    EXPECT_EQ(given.results.size(), 1U);
}
