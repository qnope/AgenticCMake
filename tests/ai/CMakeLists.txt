add_executable(agentic_cmake_ai_tests)
target_sources(agentic_cmake_ai_tests PRIVATE
    main.cpp
    mock_provider_test.cpp)
target_link_libraries(agentic_cmake_ai_tests PRIVATE AgenticCMake::ai GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_ai_tests)
target_precompile_headers(agentic_cmake_ai_tests REUSE_FROM agentic_cmake_pch_test_core)
agentic_cmake_add_gtest(agentic_cmake_ai_tests)

# T3 OpenAI format
target_sources(agentic_cmake_ai_tests PRIVATE openai_format_test.cpp)

# T4 Tool arguments
target_sources(agentic_cmake_ai_tests PRIVATE tool_arguments_test.cpp)

# T5 Tool runner
target_sources(agentic_cmake_ai_tests PRIVATE tool_runner_test.cpp)

# T6 Transcript
target_sources(agentic_cmake_ai_tests PRIVATE transcript_test.cpp)

# T7 OpenAI provider
target_sources(agentic_cmake_ai_tests PRIVATE openai_provider_test.cpp)
# OpenAiProvider.*: talks to a local QTcpServer over TCP; two tests wait for a 100 ms timeout. They run
# in their own entry, labelled "slow", and the main entry excludes them through GTEST_FILTER, which
# keeps the call of agentic_cmake_add_gtest above as it is.
set_tests_properties(agentic_cmake_ai_tests PROPERTIES ENVIRONMENT "GTEST_FILTER=-OpenAiProvider.*")
add_test(NAME agentic_cmake_ai_tests_slow COMMAND agentic_cmake_ai_tests "--gtest_filter=OpenAiProvider.*")
set_tests_properties(agentic_cmake_ai_tests_slow PROPERTIES LABELS slow TIMEOUT 60)

# T8 Condition arguments
target_sources(agentic_cmake_ai_tests PRIVATE condition_arguments_test.cpp)

# T9 Target tools
# The two "Every target tool ..." tests call all 15 target tools, each parsing its arguments and checking them
# against the JSON schema of the tool: about 1 ms under the sanitizers, so they are labelled slow.
add_executable(agentic_cmake_ai_target_tool_tests)
target_sources(agentic_cmake_ai_target_tool_tests PRIVATE main.cpp target_tool_calls_test.cpp)
target_link_libraries(agentic_cmake_ai_target_tool_tests PRIVATE AgenticCMake::ai GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_ai_target_tool_tests)
target_precompile_headers(agentic_cmake_ai_target_tool_tests REUSE_FROM agentic_cmake_pch_test_core)
# - TargetToolCallsTest.EveryTargetTool*: calls each of the 15 target tools.
agentic_cmake_add_gtest(agentic_cmake_ai_target_tool_tests SLOW "TargetToolCallsTest.EveryTargetTool*")

# T10 Option tools
target_sources(agentic_cmake_ai_tests PRIVATE option_tool_calls_test.cpp)

# T11 Move tools
target_sources(agentic_cmake_ai_tests PRIVATE move_tool_calls_test.cpp)

# T12 Edit and variable tools
target_sources(agentic_cmake_ai_tests PRIVATE edit_tool_calls_test.cpp)
# The tool apply writes the pending edits of a project on disk: its test is in its own executable, labelled slow.
add_executable(agentic_cmake_ai_disk_tests)
target_sources(agentic_cmake_ai_disk_tests PRIVATE main.cpp edit_tool_calls_disk_test.cpp)
target_link_libraries(agentic_cmake_ai_disk_tests PRIVATE AgenticCMake::ai GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_ai_disk_tests)
target_precompile_headers(agentic_cmake_ai_disk_tests REUSE_FROM agentic_cmake_pch_test_core)
# - EditToolCallsDisk.*: applies the edits of a project on disk.
agentic_cmake_add_gtest(agentic_cmake_ai_disk_tests SLOW "EditToolCallsDisk.*")

# T13 Preset tools
target_sources(agentic_cmake_ai_tests PRIVATE preset_tool_calls_test.cpp)

# T14 Agent loop
target_sources(agentic_cmake_ai_tests PRIVATE agent_test.cpp)
# The agent copies the whole conversation into each of its 50 requests: under the sanitizers this
# test takes a few ms, so it is in its own executable, labelled slow.
add_executable(agentic_cmake_ai_agent_tests)
target_sources(agentic_cmake_ai_agent_tests PRIVATE main.cpp agent_slow_test.cpp)
target_link_libraries(agentic_cmake_ai_agent_tests PRIVATE AgenticCMake::ai GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_ai_agent_tests)
target_precompile_headers(agentic_cmake_ai_agent_tests REUSE_FROM agentic_cmake_pch_test_core)
# - AgentSlow.*: 50 requests for one prompt, each with the whole conversation.
agentic_cmake_add_gtest(agentic_cmake_ai_agent_tests SLOW "AgentSlow.*")

# T15 Transcript model
target_sources(agentic_cmake_ai_tests PRIVATE transcript_model_test.cpp)

# T16 Condition tools
target_sources(agentic_cmake_ai_tests PRIVATE condition_tool_calls_test.cpp)

# T17 Read tools
target_sources(agentic_cmake_ai_tests PRIVATE read_tool_calls_fixture.cpp read_tool_calls_fixture.h read_tool_calls_test.cpp)

# T18 Tool catalog
target_sources(agentic_cmake_ai_tests PRIVATE tool_catalog_test.cpp)

# T19 Prompt session
target_sources(agentic_cmake_ai_tests PRIVATE system_prompt_test.cpp)
# Each prompt of a session copies the JSON schemas of the 43 tools of the catalog into the agent, into each request
# and into the requests the mock keeps: a few ms under the sanitizers. The tool apply also writes the pending edits
# of a project on disk. The tests of the session are in their own executable, labelled slow.
add_executable(agentic_cmake_ai_session_tests)
target_sources(agentic_cmake_ai_session_tests PRIVATE main.cpp prompt_session_disk_test.cpp prompt_session_fixture.h
    prompt_session_test.cpp)
target_link_libraries(agentic_cmake_ai_session_tests PRIVATE AgenticCMake::ai GTest::gtest agentic_cmake_test_support)
agentic_cmake_apply_options(agentic_cmake_ai_session_tests)
target_precompile_headers(agentic_cmake_ai_session_tests REUSE_FROM agentic_cmake_pch_test_core)
# - PromptSession*: prompts sent with the 43 tools of the catalog, and applies of a project on disk.
agentic_cmake_add_gtest(agentic_cmake_ai_session_tests SLOW "PromptSession*")

# Precompiled headers tools (precompiled-headers T8)
target_sources(agentic_cmake_ai_tests PRIVATE precompile_tool_calls_test.cpp)
