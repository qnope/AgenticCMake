#include <gtest/gtest.h>

#include <optional>

#include "cmake/block_condition.h"
#include "cmake/condition_blocks.h"

namespace {

using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::BranchCalls;
using agentic_cmake::cmake::ChainConditions;
using agentic_cmake::cmake::Compiler;
using agentic_cmake::cmake::CompilerTerm;
using agentic_cmake::cmake::condition_block_text;
using agentic_cmake::cmake::OptionTerm;

const BlockCondition Msvc{.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}};
const BlockCondition Gnu{.compiler = CompilerTerm{.compilers = {Compiler::Gnu}}};
const BlockCondition Sanitizers{.option = OptionTerm{.name = "ENABLE_SANITIZERS"}};

}  // namespace

TEST(ConditionBlocks, OneBranchWithOneCall) {
    const ChainConditions chain{Sanitizers};
    const BranchCalls calls{{"target_link_libraries(app PRIVATE asan)"}};
    EXPECT_EQ(condition_block_text(chain, calls), "if(ENABLE_SANITIZERS)\n"
                                                  "    target_link_libraries(app PRIVATE asan)\n"
                                                  "endif()");
}

TEST(ConditionBlocks, IfWithElseAndAMultiLineCall) {
    const ChainConditions chain{Msvc, std::nullopt};
    const BranchCalls calls{{"target_compile_options(app PRIVATE /W4)"},
                            {"target_compile_options(app PRIVATE\n    -Wall\n    -Wextra)"}};
    EXPECT_EQ(condition_block_text(chain, calls), "if(MSVC)\n"
                                                  "    target_compile_options(app PRIVATE /W4)\n"
                                                  "else()\n"
                                                  "    target_compile_options(app PRIVATE\n"
                                                  "        -Wall\n"
                                                  "        -Wextra)\n"
                                                  "endif()");
}

TEST(ConditionBlocks, ElseifAndElseBranchesInOrderWithSeveralCalls) {
    const ChainConditions chain{Msvc, Gnu, std::nullopt};
    const BranchCalls calls{{"target_compile_options(app PRIVATE /W4)", "target_compile_definitions(app PRIVATE WIN)"},
                            {"target_compile_options(app PRIVATE -Wall)"},
                            {"target_compile_options(app PRIVATE -Weverything)"}};
    EXPECT_EQ(condition_block_text(chain, calls), "if(MSVC)\n"
                                                  "    target_compile_options(app PRIVATE /W4)\n"
                                                  "    target_compile_definitions(app PRIVATE WIN)\n"
                                                  "elseif(CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\")\n"
                                                  "    target_compile_options(app PRIVATE -Wall)\n"
                                                  "else()\n"
                                                  "    target_compile_options(app PRIVATE -Weverything)\n"
                                                  "endif()");
}

TEST(ConditionBlocks, EmptyBranchBeforeABranchWithCallsIsWrittenEmpty) {
    const ChainConditions chain{Msvc, Gnu, std::nullopt};
    const BranchCalls calls{{}, {}, {"target_compile_options(app PRIVATE -Wall)"}};
    EXPECT_EQ(condition_block_text(chain, calls), "if(MSVC)\n"
                                                  "elseif(CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\")\n"
                                                  "else()\n"
                                                  "    target_compile_options(app PRIVATE -Wall)\n"
                                                  "endif()");
}

TEST(ConditionBlocks, TrailingEmptyBranchesAreDropped) {
    const ChainConditions chain{Msvc, Gnu, std::nullopt};
    const BranchCalls calls{{"target_compile_options(app PRIVATE /W4)"}, {}, {}};
    EXPECT_EQ(condition_block_text(chain, calls), "if(MSVC)\n"
                                                  "    target_compile_options(app PRIVATE /W4)\n"
                                                  "endif()");
}

TEST(ConditionBlocks, ChainWithNoCallGivesNoText) {
    const ChainConditions chain{Msvc, std::nullopt};
    EXPECT_EQ(condition_block_text(chain, BranchCalls{{}, {}}), "");
}
