#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "cmake/command_parser.h"

namespace {

using agentic_cmake::cmake::Argument;
using agentic_cmake::cmake::ArgumentKind;
using agentic_cmake::cmake::CommandCall;
using agentic_cmake::cmake::expand_arguments;
using agentic_cmake::cmake::parse_commands;
using agentic_cmake::cmake::Variables;
using Strings = std::vector<std::string>;

Strings values_of(const CommandCall& call) {
    auto values = Strings{};
    for (const auto& argument : call.arguments) {
        values.push_back(argument.value);
    }
    return values;
}

// The arguments of the only call of `text`.
std::vector<Argument> arguments_of(std::string_view text) {
    const auto calls = parse_commands(text);
    EXPECT_EQ(calls.size(), 1U);
    return calls.empty() ? std::vector<Argument>{} : calls.front().arguments;
}

}  // namespace

TEST(CommandParser, CallOnOneLineGivesLowerCaseNameArgumentsAndLine) {
    const auto calls = parse_commands("\nADD_EXECUTABLE(app main.cpp)\n");
    ASSERT_EQ(calls.size(), 1U);
    EXPECT_EQ(calls[0].name, "add_executable");
    EXPECT_EQ(values_of(calls[0]), (Strings{"app", "main.cpp"}));
    EXPECT_EQ(calls[0].line, 2);
}

TEST(CommandParser, CallsAreGivenInOrder) {
    const auto calls = parse_commands("project(p)\nadd_library(core)\n");
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls[0].name, "project");
    EXPECT_EQ(calls[1].name, "add_library");
    EXPECT_EQ(calls[1].line, 2);
}

TEST(CommandParser, CallOnSeveralLinesStartsAtTheLineOfItsName) {
    const auto calls = parse_commands("project(p)\n\nadd_library(core\n    a.cpp\n    b.cpp)\nf()\n");
    ASSERT_EQ(calls.size(), 3U);
    EXPECT_EQ(calls[1].line, 3);
    EXPECT_EQ(values_of(calls[1]), (Strings{"core", "a.cpp", "b.cpp"}));
    EXPECT_EQ(calls[2].line, 6);
}

TEST(CommandParser, QuotedArgumentKeepsSpacesAndTurnsEscapesIntoCharacters) {
    const auto arguments = arguments_of(R"(message("a b  \"c\"\nd"))");
    ASSERT_EQ(arguments.size(), 1U);
    EXPECT_EQ(arguments[0].value, "a b  \"c\"\nd");
}

TEST(CommandParser, BracketArgumentsAreKeptAsIs) {
    const auto arguments = arguments_of("f([[a b]] [=[x]]y]=] [[${A}\\n]])");
    ASSERT_EQ(arguments.size(), 3U);
    EXPECT_EQ(arguments[0].value, "a b");
    EXPECT_EQ(arguments[1].value, "x]]y");
    EXPECT_EQ(arguments[2].value, "${A}\\n");
    EXPECT_EQ(arguments[0].kind, ArgumentKind::Bracket);
}

TEST(CommandParser, CommentsGiveNoCallAndNoArgument) {
    const auto calls = parse_commands(
        "# f(x)\n"
        "#[[ g(y)\n) ]]\n"
        "h(a # i(z)\n"
        "  #[[ ) ]] b)\n");
    ASSERT_EQ(calls.size(), 1U);
    EXPECT_EQ(calls[0].name, "h");
    EXPECT_EQ(calls[0].line, 4);
    EXPECT_EQ(values_of(calls[0]), (Strings{"a", "b"}));
}

TEST(CommandParser, ParenthesesInsideQuotedArgumentDoNotCloseTheCall) {
    const auto calls = parse_commands("f(\"a)b\" c)\ng()\n");
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(values_of(calls[0]), (Strings{"a)b", "c"}));
}

TEST(CommandParser, NestedParenthesesAreArgumentsOfTheirOwn) {
    const auto calls = parse_commands("if((A AND B) OR C)\nendif()\n");
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(values_of(calls[0]), (Strings{"(", "A", "AND", "B", ")", "OR", "C"}));
}

TEST(CommandParser, EachArgumentTellsWhetherItWasQuoted) {
    const auto arguments = arguments_of(R"(f(a;b "a;b"))");
    ASSERT_EQ(arguments.size(), 2U);
    EXPECT_EQ(arguments[0].kind, ArgumentKind::Unquoted);
    EXPECT_EQ(arguments[1].kind, ArgumentKind::Quoted);
}

TEST(CommandParser, UnquotedListGivesOneArgumentPerItemAndQuotedListStaysOne) {
    EXPECT_EQ(expand_arguments(arguments_of(R"(f(a;b "a;b"))"), {}), (Strings{"a", "b", "a;b"}));
}

TEST(CommandParser, UnquotedReferenceToAListGivesOneArgumentPerItem) {
    const Variables variables{{"LIST", "a;b"}};
    EXPECT_EQ(expand_arguments(arguments_of("f(${LIST} x${LIST})"), variables),
              (Strings{"a", "b", "xa", "b"}));
}

TEST(CommandParser, UnquotedReferenceToUnknownVariableGivesNoArgument) {
    EXPECT_EQ(expand_arguments(arguments_of(R"(f(a ${UNKNOWN} "${UNKNOWN}"))"), {}),
              (Strings{"a", ""}));
}

TEST(CommandParser, BracketArgumentIsNeitherExpandedNorSplit) {
    const Variables variables{{"A", "x"}};
    EXPECT_EQ(expand_arguments(arguments_of("f([[${A};b]])"), variables), (Strings{"${A};b"}));
}

TEST(CommandParser, QuotedPartOfAnUnquotedArgumentStaysInItWithItsQuotes) {
    const auto arguments = arguments_of(R"(f(DIR="${A}/.." K="b c" a"x"b"y"z Q=1))");
    EXPECT_EQ(arguments, (std::vector<Argument>{{R"(DIR="${A}/..")", ArgumentKind::Unquoted},
                                                {R"(K="b c")", ArgumentKind::Unquoted},
                                                {R"(a"x"b"y"z)", ArgumentKind::Unquoted},
                                                {"Q=1", ArgumentKind::Unquoted}}));
}

TEST(CommandParser, QuotedPartOfAnUnquotedArgumentResolvesEscapesAndAllowsMakeVariables) {
    EXPECT_EQ(values_of(parse_commands(R"(f(a="b\"c" -Da="$(X) y" g))").front()),
              (Strings{R"(a="b"c")", R"(-Da="$(X) y")", "g"}));
}

TEST(CommandParser, QuotedPartWithAParenthesisIsAQuotedArgumentOfItsOwn) {
    EXPECT_EQ(arguments_of(R"x(f(a="b(c)" e))x"),
              (std::vector<Argument>{{"a=", ArgumentKind::Unquoted},
                                     {"b(c)", ArgumentKind::Quoted},
                                     {"e", ArgumentKind::Unquoted}}));
}

TEST(CommandParser, QuotedPartOfAnUnquotedArgumentIsExpandedAndSplitLikeIt) {
    const Variables variables{{"V", "vv"}};
    EXPECT_EQ(expand_arguments(arguments_of(R"(f(K="${V}/x" a="b;c"))"), variables),
              (Strings{R"(K="vv/x")", R"(a="b)", R"(c")"}));
}

TEST(CommandParser, AcceptanceCallsOfAFile) {
    const auto calls = parse_commands(
        "# the core library\n"
        "add_library(core STATIC\n"
        "    a.cpp \"b c.cpp\" [[raw]])\n"
        "set(L x;y)\n");
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls[0].name, "add_library");
    EXPECT_EQ(calls[0].line, 2);
    EXPECT_EQ(expand_arguments(calls[0].arguments, {}),
              (Strings{"core", "STATIC", "a.cpp", "b c.cpp", "raw"}));
    EXPECT_EQ(calls[1].name, "set");
    EXPECT_EQ(calls[1].line, 4);
    EXPECT_EQ(expand_arguments(calls[1].arguments, {}), (Strings{"L", "x", "y"}));
}

TEST(CommandParser, AcceptanceExpandedArgumentsOfALink) {
    const Variables variables{{"LIBS", "a;b"}};
    EXPECT_EQ(expand_arguments(arguments_of(R"(target_link_libraries(app ${LIBS} "${LIBS}"))"),
                               variables),
              (Strings{"app", "a", "b", "a;b"}));
}
