# The prompt panel logic: the chat types, the providers of a large language model and the tools
# the model calls. Qt Core and Qt Network, never Gui or Widgets. It uses tool and settings.
find_package(nlohmann_json CONFIG REQUIRED)

add_library(agentic_cmake_ai STATIC)
add_library(AgenticCMake::ai ALIAS agentic_cmake_ai)
target_sources(agentic_cmake_ai PRIVATE
    chat.h
    fwd_decls.h
    large_language_model_provider.h
    mock_provider.cpp
    mock_provider.h)
# The chat types carry the JSON schema of the tool definitions, so the users of this target see nlohmann too.
target_link_libraries(agentic_cmake_ai
    PUBLIC Qt6::Core Qt6::Network AgenticCMake::tool AgenticCMake::settings AgenticCMake::pch_core
        nlohmann_json::nlohmann_json)
target_include_directories(agentic_cmake_ai PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
agentic_cmake_apply_options(agentic_cmake_ai)
target_precompile_headers(agentic_cmake_ai REUSE_FROM agentic_cmake_pch_core)
set_target_properties(agentic_cmake_ai PROPERTIES AUTOMOC OFF)

# T3 OpenAI format
target_sources(agentic_cmake_ai PRIVATE openai_format.cpp openai_format.h)

# T4 Tool arguments
target_sources(agentic_cmake_ai PRIVATE ai_tool.h tool_arguments.cpp tool_arguments.h)

# T5 Tool runner
target_sources(agentic_cmake_ai PRIVATE tool_runner.cpp tool_runner.h)

# T6 Transcript
target_sources(agentic_cmake_ai PRIVATE transcript.cpp transcript.h)

# T7 OpenAI provider
target_sources(agentic_cmake_ai PRIVATE openai_provider.cpp openai_provider.h)

# T8 Condition arguments
target_sources(agentic_cmake_ai PRIVATE condition_arguments.cpp condition_arguments.h)

# T9 Target tools
target_sources(agentic_cmake_ai PRIVATE target_tool_calls.cpp target_tool_calls.h target_tool_helpers.h
    target_value_tool_calls.cpp)

# T10 Option tools
target_sources(agentic_cmake_ai PRIVATE option_tool_calls.cpp option_tool_calls.h)

# T11 Move tools
target_sources(agentic_cmake_ai PRIVATE move_tool_calls.cpp move_tool_calls.h)

# T12 Edit and variable tools
target_sources(agentic_cmake_ai PRIVATE edit_tool_calls.cpp edit_tool_calls.h)

# T13 Preset tools
target_sources(agentic_cmake_ai PRIVATE preset_tool_calls.cpp preset_tool_calls.h)

# T14 Agent loop
target_sources(agentic_cmake_ai PRIVATE agent.cpp agent.h)

# T15 Transcript model
target_sources(agentic_cmake_ai PRIVATE transcript_model.cpp transcript_model.h)

# T16 Condition tools
target_sources(agentic_cmake_ai PRIVATE condition_tool_calls.cpp condition_tool_calls.h)

# T17 Read tools
target_sources(agentic_cmake_ai PRIVATE read_tool_calls.cpp read_tool_calls.h)

# T18 Tool catalog
target_sources(agentic_cmake_ai PRIVATE tool_catalog.cpp tool_catalog.h)

# T19 Prompt session
target_sources(agentic_cmake_ai PRIVATE prompt_session.cpp prompt_session.h system_prompt.cpp system_prompt.h)
