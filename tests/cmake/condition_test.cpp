#include <gtest/gtest.h>

#include <clocale>
#include <initializer_list>
#include <string>
#include <vector>

#include "cmake/command_parser.h"
#include "cmake/condition.h"

namespace {

using agentic_cmake::cmake::Argument;
using agentic_cmake::cmake::ArgumentKind;
using agentic_cmake::cmake::Condition;
using agentic_cmake::cmake::evaluate_condition;
using agentic_cmake::cmake::parse_commands;
using agentic_cmake::cmake::VariableNames;
using agentic_cmake::cmake::Variables;

const Variables Table{{"BUILD_TESTS", "ON"}, {"VERSION", "3.10"}, {"OLD", "3.9"},
                      {"EMPTY", ""},         {"OFF_VAR", "OFF"}, {"NAME", "app"},
                      {"COUNT", "4"},        {"MISSING_LIB", "Foo-NOTFOUND"}};

// The condition of `if(<condition>)`, as the parser gives its arguments.
Condition evaluate(const std::string& condition, const Variables& variables = Table,
                   const VariableNames& set_names = {}) {
    const auto calls = parse_commands("if(" + condition + ")\n");
    return evaluate_condition(calls.at(0).arguments, variables, set_names);
}

void expect_each(std::initializer_list<const char*> conditions, Condition expected) {
    for (const char* condition : conditions) {
        EXPECT_EQ(evaluate(condition), expected) << "if(" << condition << ")";
    }
}

}  // namespace

TEST(Condition, TrueConstantsAreTrue) {
    expect_each({"ON", "TRUE", "YES", "Y", "1", "42", "on", "True", "-3", "0.5"}, Condition::True);
}

// A locale with a decimal comma (that QCoreApplication sets from LANG=fr_FR) does not change how numbers read.
TEST(Condition, DecimalNumbersDoNotDependOnTheLocale) {
    const std::string previous = std::setlocale(LC_NUMERIC, nullptr);
    if (std::setlocale(LC_NUMERIC, "fr_FR.UTF-8") == nullptr) GTEST_SKIP() << "no fr_FR.UTF-8 locale";
    const Condition half = evaluate("0.5");
    const Condition zero = evaluate("0.0");
    const Condition less = evaluate("VERSION LESS OLD");
    std::setlocale(LC_NUMERIC, previous.c_str());
    EXPECT_EQ(half, Condition::True);
    EXPECT_EQ(zero, Condition::False);
    EXPECT_EQ(less, Condition::True);
}

TEST(Condition, FalseConstantsAreFalse) {
    expect_each({"OFF", "FALSE", "NO", "N", "0", "IGNORE", "NOTFOUND", "\"\"", "X-NOTFOUND",
                 "off", "0.0"},
                Condition::False);
}

TEST(Condition, KnownVariableIsTrueOrFalseByItsValue) {
    expect_each({"BUILD_TESTS", "NAME", "VERSION"}, Condition::True);
    expect_each({"OFF_VAR", "EMPTY", "MISSING_LIB"}, Condition::False);
}

TEST(Condition, DefinedIsTrueForAKnownVariable) {
    expect_each({"DEFINED BUILD_TESTS", "DEFINED EMPTY"}, Condition::True);
}

TEST(Condition, DefinedIsUndecidedForAVariableNeverSet) {
    EXPECT_EQ(evaluate("DEFINED WIN32"), Condition::Undecided);
}

TEST(Condition, NotNegates) {
    EXPECT_EQ(evaluate("NOT BUILD_TESTS"), Condition::False);
    EXPECT_EQ(evaluate("NOT OFF"), Condition::True);
    EXPECT_EQ(evaluate("NOT (NOT ON)"), Condition::True);
}

TEST(Condition, ChainedNotIsMalformedAndUndecided) {
    expect_each({"NOT NOT ON", "NOT NOT NOT ON", "NOT NOT BUILD_TESTS", "ON AND NOT NOT ON",
                 "(NOT NOT ON)", "NOT (NOT NOT ON)", "NOT NOT DEFINED NAME"},
                Condition::Undecided);
}

TEST(Condition, AndIsTrueOnlyWhenBothAreTrue) {
    expect_each({"ON AND ON"}, Condition::True);
    expect_each({"ON AND OFF", "OFF AND ON", "OFF AND OFF"}, Condition::False);
}

TEST(Condition, OrIsTrueWhenEitherIsTrue) {
    expect_each({"ON OR OFF", "OFF OR ON", "ON OR ON"}, Condition::True);
    expect_each({"OFF OR OFF"}, Condition::False);
}

TEST(Condition, NotBindsTighterThanAnd) {
    EXPECT_EQ(evaluate("NOT OFF AND OFF"), Condition::False);
}

TEST(Condition, AndAndOrAreReadLeftToRight) {
    EXPECT_EQ(evaluate("ON OR ON AND OFF"), Condition::False);
    EXPECT_EQ(evaluate("OFF AND ON OR ON"), Condition::True);
}

TEST(Condition, ParenthesesGroupFirst) {
    EXPECT_EQ(evaluate("(ON OR ON) AND OFF"), Condition::False);
    EXPECT_EQ(evaluate("NOT (OFF OR ON)"), Condition::False);
    EXPECT_EQ(evaluate("((OFF) OR ON)"), Condition::True);
}

TEST(Condition, StrequalComparesStrings) {
    expect_each({"abc STREQUAL abc", "NAME STREQUAL app", "NAME STREQUAL \"app\""},
                Condition::True);
    expect_each({"abc STREQUAL abd", "NAME STREQUAL other", "\"NAME\" STREQUAL app"},
                Condition::False);
}

TEST(Condition, NumberComparisonsCompareNumbers) {
    expect_each({"10 EQUAL 10", "COUNT EQUAL 4", "9 LESS 10", "COUNT GREATER 3",
                 "4 LESS_EQUAL COUNT", "5 GREATER_EQUAL COUNT"},
                Condition::True);
    expect_each({"10 EQUAL 9", "10 LESS 9", "COUNT GREATER 4", "5 LESS_EQUAL COUNT",
                 "3 GREATER_EQUAL COUNT", "abc EQUAL abc"},
                Condition::False);
}

TEST(Condition, VersionComparisonsCompareEachComponent) {
    expect_each({"3.10 VERSION_GREATER 3.9", "3.9 VERSION_LESS 3.10", "3.2 VERSION_EQUAL 3.2.0",
                 "VERSION VERSION_GREATER OLD", "OLD VERSION_LESS VERSION"},
                Condition::True);
    expect_each({"3.10 VERSION_LESS 3.9", "3.9 VERSION_GREATER 3.10", "3.2 VERSION_EQUAL 3.20"},
                Condition::False);
}

TEST(Condition, QuotedArgumentIsNeverDereferenced) {
    EXPECT_EQ(evaluate("\"BUILD_TESTS\""), Condition::False);
    EXPECT_EQ(evaluate("\"NAME\" STREQUAL \"NAME\""), Condition::True);
    EXPECT_EQ(evaluate("\"COUNT\" EQUAL 4"), Condition::False);
}

TEST(Condition, QuotedKeywordIsAString) {
    EXPECT_EQ(evaluate("\"NOT\" STREQUAL \"NOT\""), Condition::True);
    EXPECT_EQ(evaluate("ON \"AND\""), Condition::Undecided);
}

TEST(Condition, VariableReferencesAreExpandedFirst) {
    const std::vector<Argument> arguments{{"${NAME}", ArgumentKind::Unquoted},
                                          {"STREQUAL", ArgumentKind::Unquoted},
                                          {"app", ArgumentKind::Quoted}};
    EXPECT_EQ(evaluate_condition(arguments, Table), Condition::True);
}

TEST(Condition, VariableNeverSetIsUndecided) {
    expect_each({"WIN32", "Foo_FOUND", "CMAKE_SYSTEM_NAME STREQUAL Linux",
                 "Linux STREQUAL CMAKE_SYSTEM_NAME", "\"${WIN32}\""},
                Condition::Undecided);
}

TEST(Condition, OperatorOutsideTheSupportedOnesIsUndecided) {
    expect_each({"TARGET x", "EXISTS p", "a MATCHES b", "COMMAND foo", "x IN_LIST NAME"},
                Condition::Undecided);
}

TEST(Condition, KnownSideDecidesAndOrDespiteAnUndecidedSide) {
    expect_each({"FALSE AND WIN32", "WIN32 AND FALSE", "TARGET x AND OFF"}, Condition::False);
    expect_each({"TRUE OR WIN32", "WIN32 OR TRUE", "EXISTS p OR ON"}, Condition::True);
}

TEST(Condition, UndecidedSideKeepsAndNotUndecided) {
    expect_each({"TRUE AND WIN32", "NOT WIN32", "FALSE OR WIN32"}, Condition::Undecided);
}

TEST(Condition, MalformedConditionIsUndecided) {
    expect_each({"NOT", "ON AND", "a STREQUAL"}, Condition::Undecided);
}

TEST(Condition, EmptyConditionIsFalse) {
    expect_each({"", "${EMPTY}", "${EMPTY} ${EMPTY}"}, Condition::False);
}

TEST(Condition, UnquotedReferenceToAnEmptyValueIsDropped) {
    EXPECT_EQ(evaluate("NOT ${EMPTY}"), Condition::Undecided);  // the variable `NOT`, never set
    Variables keywords = Table;
    keywords.insert({{"NOT", "ON"}, {"DEFINED", "OFF"}});
    EXPECT_EQ(evaluate("NOT ${EMPTY}", keywords), Condition::True);
    EXPECT_EQ(evaluate("DEFINED ${EMPTY}", keywords), Condition::False);
    EXPECT_EQ(evaluate("NOT ${PLAIN}", keywords, VariableNames{"PLAIN"}), Condition::True);
}

TEST(Condition, ConditionThatCMakeRejectsOnceAnEmptyValueIsDroppedIsUndecided) {
    expect_each({"${EMPTY} STREQUAL \"\"", "${EMPTY} OR TRUE", "${EMPTY} AND TRUE"}, Condition::Undecided);
}

TEST(Condition, UnquotedReferenceToAVariableNeverSetStaysUndecided) {
    expect_each({"${WIN32}", "NOT ${WIN32}", "${WIN32} STREQUAL \"\""}, Condition::Undecided);
}

TEST(Condition, UnbalancedParenthesisIsUndecided) {
    const Argument open{"(", ArgumentKind::Unquoted};
    const Argument close{")", ArgumentKind::Unquoted};
    const Argument on{"ON", ArgumentKind::Unquoted};
    EXPECT_EQ(evaluate_condition({open, on}, Table), Condition::Undecided);
    EXPECT_EQ(evaluate_condition({on, close}, Table), Condition::Undecided);
}

TEST(Condition, AcceptanceExample) {
    const Variables variables{{"BUILD_TESTS", "ON"}, {"VERSION", "3.10"}};
    EXPECT_EQ(evaluate("BUILD_TESTS AND VERSION VERSION_GREATER 3.2", variables), Condition::True);
    EXPECT_EQ(evaluate("NOT BUILD_TESTS", variables), Condition::False);
    EXPECT_EQ(evaluate("WIN32", variables), Condition::Undecided);
    EXPECT_EQ(evaluate("FALSE AND WIN32", variables), Condition::False);
}

TEST(Condition, NameThatTheProjectSetsButAbsentFromTheScopeIsUndefined) {
    const VariableNames set_names{"PLAIN", "BUILD_TESTS"};
    for (const char* condition : {"PLAIN", "DEFINED PLAIN", "${PLAIN}", "PLAIN AND WIN32"}) {
        EXPECT_EQ(evaluate(condition, Table, set_names), Condition::False) << "if(" << condition << ")";
    }
    for (const char* condition : {"NOT PLAIN", "NOT DEFINED PLAIN", "\"${PLAIN}\" STREQUAL \"\"",
                                  "PLAIN STREQUAL \"PLAIN\"", "BUILD_TESTS", "DEFINED BUILD_TESTS"}) {
        EXPECT_EQ(evaluate(condition, Table, set_names), Condition::True) << "if(" << condition << ")";
    }
    EXPECT_EQ(evaluate("WIN32", Table, set_names), Condition::Undecided);
    EXPECT_EQ(evaluate("DEFINED WIN32", Table, set_names), Condition::Undecided);
}
