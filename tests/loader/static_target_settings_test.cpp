#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/static_reader.h"
#include "model/project.h"
#include "model/target_settings.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::SettingValue;
using model::TargetSettings;
using model::Visibility;
using Values = std::vector<SettingValue>;
using namespace static_reader_test;

// The declared settings of `name` in the project of the root file `root`.
TargetSettings declared(const std::string& root, const std::string& name) {
    return target(read({{"CMakeLists.txt", root}}).project, name).declared;
}

TEST(StaticTargetSettings, EachCallLandsInItsCategoryWithItsVisibilityInCallOrder) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_compile_features(app PUBLIC cxx_std_26)\n"
                                   "target_compile_definitions(app PRIVATE A=1 B)\n"
                                   "target_include_directories(app INTERFACE inc)\n"
                                   "target_compile_options(app PRIVATE -Wall)\n"
                                   "target_compile_definitions(app PUBLIC C)\n",
                                   "app");

    EXPECT_EQ(settings.compile_features, (Values{{"cxx_std_26", Visibility::Public}}));
    EXPECT_EQ(settings.compile_definitions,
              (Values{{"A=1", Visibility::Private}, {"B", Visibility::Private}, {"C", Visibility::Public}}));
    EXPECT_EQ(settings.include_directories, (Values{{"inc", Visibility::Interface}}));
    EXPECT_EQ(settings.compile_options, (Values{{"-Wall", Visibility::Private}}));
    EXPECT_TRUE(settings.links.empty());
    EXPECT_TRUE(settings.sources.empty());
}

TEST(StaticTargetSettings, EachValueHasTheVisibilityOfTheKeywordBeforeIt) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_compile_definitions(app PUBLIC a PRIVATE b)\n",
                                   "app");

    EXPECT_EQ(settings.compile_definitions, (Values{{"a", Visibility::Public}, {"b", Visibility::Private}}));
}

TEST(StaticTargetSettings, SystemBeforeAndAfterAreNoValues) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_include_directories(app SYSTEM BEFORE PUBLIC inc AFTER PRIVATE src)\n"
                                   "target_compile_options(app BEFORE PRIVATE -O2)\n",
                                   "app");

    EXPECT_EQ(settings.include_directories, (Values{{"inc", Visibility::Public}, {"src", Visibility::Private}}));
    EXPECT_EQ(settings.compile_options, (Values{{"-O2", Visibility::Private}}));
}

TEST(StaticTargetSettings, SourcesOfAddExecutableAddLibraryAndTargetSources) {
    const auto project = read({{"CMakeLists.txt",
                                "add_executable(app main.cpp)\n"
                                "add_library(core STATIC core.cpp)\n"
                                "target_sources(app PRIVATE a.cpp PUBLIC FILE_SET HEADERS BASE_DIRS inc FILES a.h)\n"}})
                             .project;

    EXPECT_EQ(target(project, "app").declared.sources,
              (Values{{"main.cpp", Visibility::Private}, {"a.cpp", Visibility::Private}, {"a.h", Visibility::Public}}));
    EXPECT_EQ(target(project, "core").declared.sources, (Values{{"core.cpp", Visibility::Private}}));
}

TEST(StaticTargetSettings, FileSetTypeAndItsNameAreNoSources) {
    const auto settings =
        declared("add_library(core)\n"
                 "target_sources(core INTERFACE FILE_SET api TYPE HEADERS BASE_DIRS a b FILES x.h y.h PRIVATE z.cpp)\n",
                 "core");

    EXPECT_EQ(settings.sources,
              (Values{{"x.h", Visibility::Interface}, {"y.h", Visibility::Interface}, {"z.cpp", Visibility::Private}}));
}

TEST(StaticTargetSettings, LinksHaveTheirVisibility) {
    const auto project = read({{"CMakeLists.txt", "add_executable(app)\nadd_library(core)\n"
                                                  "target_link_libraries(app PUBLIC core PRIVATE m)\n"}})
                             .project;

    EXPECT_EQ(target(project, "app").declared.links,
              (Values{{"core", Visibility::Public}, {"m", Visibility::Private}}));
    EXPECT_EQ(target(project, "app").dependencies, (std::vector<std::string>{"core", "m"}));
}

TEST(StaticTargetSettings, LinksWithoutKeywordHaveNoVisibility) {
    const auto settings = declared("add_executable(app)\nadd_library(core)\ntarget_link_libraries(app core)\n", "app");

    EXPECT_EQ(settings.links, (Values{{"core", Visibility::None}}));
}

TEST(StaticTargetSettings, OldLinkKeywordsCountAsTheirVisibility) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_link_libraries(app LINK_PUBLIC a LINK_PRIVATE b\n"
                                   "    LINK_INTERFACE_LIBRARIES c)\n",
                                   "app");

    EXPECT_EQ(settings.links,
              (Values{{"a", Visibility::Public}, {"b", Visibility::Private}, {"c", Visibility::Interface}}));
}

TEST(StaticTargetSettings, KnownVariableIsExpanded) {
    const auto settings = declared("set(DEFS A=1 B)\nadd_executable(app)\n"
                                   "target_compile_definitions(app PRIVATE ${DEFS})\n",
                                   "app");

    EXPECT_EQ(settings.compile_definitions, (Values{{"A=1", Visibility::Private}, {"B", Visibility::Private}}));
}

TEST(StaticTargetSettings, UnknownVariableAndGeneratorExpressionAreKeptAsWritten) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_compile_options(app PRIVATE ${GONE} $<$<CONFIG:Debug>:-g>)\n",
                                   "app");

    EXPECT_EQ(settings.compile_options,
              (Values{{"${GONE}", Visibility::Private}, {"$<$<CONFIG:Debug>:-g>", Visibility::Private}}));
}

TEST(StaticTargetSettings, UnquotedGeneratorExpressionWithSpacesIsOneValueAsCMakeStoresIt) {
    const auto settings = declared("set(gnu \"$<CXX_COMPILER_ID:GNU>\")\n"
                                   "add_executable(app main.cpp $<$<BOOL:ON>:a.cpp b.cpp>)\n"
                                   "target_compile_options(app PRIVATE $<${gnu}:-Wall -Wextra> -g\n"
                                   "    $<$<AND:$<CONFIG:Debug>,${gnu}>:-O0 PUBLIC -g3>)\n",
                                   "app");

    EXPECT_EQ(settings.compile_options, (Values{{"$<$<CXX_COMPILER_ID:GNU>:-Wall;-Wextra>", Visibility::Private},
                                                {"-g", Visibility::Private},
                                                {"$<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:GNU>>:-O0;PUBLIC;-g3>",
                                                 Visibility::Private}}));
    EXPECT_EQ(settings.sources,
              (Values{{"main.cpp", Visibility::Private}, {"$<$<BOOL:ON>:a.cpp;b.cpp>", Visibility::Private}}));
}

TEST(StaticTargetSettings, GeneratorExpressionOfAListVariableIsOneValue) {
    const auto settings = declared("set(flags -fa -fb)\nadd_executable(app)\n"
                                   "target_compile_options(app PRIVATE $<$<CONFIG:Debug>:${flags}>)\n",
                                   "app");

    EXPECT_EQ(settings.compile_options, (Values{{"$<$<CONFIG:Debug>:-fa;-fb>", Visibility::Private}}));
}

TEST(StaticTargetSettings, SourceFolderVariablesAreKeptAsWritten) {
    const auto project = read({{"CMakeLists.txt",
                                "set(inc ${CMAKE_SOURCE_DIR}/inc)\n"
                                "add_subdirectory(src/lib)\n"
                                "add_executable(app ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)\n"
                                "target_include_directories(app PRIVATE ${inc} ${CMAKE_CURRENT_LIST_DIR}/x)\n"},
                               {"src/lib/CMakeLists.txt",
                                "add_library(lib)\n"
                                "target_include_directories(lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..\n"
                                "    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> other)\n"}})
                             .project;

    EXPECT_EQ(target(project, "app").declared.sources,
              (Values{{"${CMAKE_CURRENT_SOURCE_DIR}/main.cpp", Visibility::Private}}));
    EXPECT_EQ(target(project, "app").declared.include_directories,
              (Values{{"${inc}", Visibility::Private}, {"${CMAKE_CURRENT_LIST_DIR}/x", Visibility::Private}}));
    EXPECT_EQ(target(project, "lib").declared.include_directories,
              (Values{{"${CMAKE_CURRENT_SOURCE_DIR}/..", Visibility::Public},
                      {"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>", Visibility::Public},
                      {"other", Visibility::Public}}));
}

TEST(StaticTargetSettings, DefinitionWithAQuotedValueIsOneValueWithItsQuotesAsCMakeStoresIt) {
    const auto settings = declared("set(V vv)\nadd_executable(app)\n"
                                   "target_compile_definitions(app PRIVATE\n"
                                   "    DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/..\" K=\"${V}/x\" P=\"plain\" Q=1)\n",
                                   "app");

    EXPECT_EQ(settings.compile_definitions, (Values{{R"(DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")", Visibility::Private},
                                                    {R"(K="vv/x")", Visibility::Private},
                                                    {R"(P="plain")", Visibility::Private},
                                                    {"Q=1", Visibility::Private}}));
}

TEST(StaticTargetSettings, CallOnAnUndefinedOrImportedTargetAddsNothing) {
    const auto project = read({{"CMakeLists.txt", "add_library(ext STATIC IMPORTED)\n"
                                                  "target_compile_definitions(ext INTERFACE A)\n"
                                                  "target_compile_definitions(nowhere PRIVATE B)\n"
                                                  "add_executable(app)\n"
                                                  "target_link_libraries(app ext)\n"}})
                             .project;

    EXPECT_EQ(target(project, "ext").declared, TargetSettings{});
    EXPECT_FALSE(project.find_target("nowhere").has_value());
    EXPECT_TRUE(target(project, "app").declared.compile_definitions.empty());
}

TEST(StaticTargetSettings, PrecompiledHeadersHaveTheirVisibilityInOrderWithTheirCall) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_precompile_headers(app PUBLIC <vector> PRIVATE pch.h \"<map>\")\n",
                                   "app");

    EXPECT_EQ(settings.precompile_headers, (Values{{"<vector>", Visibility::Public},
                                                   {"pch.h", Visibility::Private},
                                                   {"<map>", Visibility::Private}}));
    for (const auto& header : settings.precompile_headers) {
        EXPECT_EQ(header.call, (model::DeclaringCall{.file = "CMakeLists.txt", .line = 2})) << header.value;
    }
    EXPECT_TRUE(settings.precompile_reuse.empty());
}

TEST(StaticTargetSettings, ReuseFromIsTheReuseWithoutVisibilityAndNoHeader) {
    const auto settings = declared("add_library(core STATIC)\n"
                                   "target_precompile_headers(core PRIVATE pch.h)\n"
                                   "add_executable(app)\n"
                                   "target_precompile_headers(app REUSE_FROM core)\n",
                                   "app");

    ASSERT_EQ(settings.precompile_reuse, (Values{{"core", Visibility::None}}));
    EXPECT_EQ(settings.precompile_reuse.front().call, (model::DeclaringCall{.file = "CMakeLists.txt", .line = 4}));
    EXPECT_TRUE(settings.precompile_headers.empty());
}

TEST(StaticTargetSettings, TwoPrecompileHeaderCallsGiveTheHeadersOfBothInOrder) {
    const auto settings = declared("add_executable(app)\n"
                                   "target_precompile_headers(app PRIVATE a.h)\n"
                                   "target_precompile_headers(app PUBLIC <b>)\n",
                                   "app");

    EXPECT_EQ(settings.precompile_headers, (Values{{"a.h", Visibility::Private}, {"<b>", Visibility::Public}}));
}

TEST(StaticTargetSettings, AcceptanceProjectReadsTheHeadersOfCoreAndTheReuseOfApp) {
    const auto project = read({{"CMakeLists.txt", "add_library(core STATIC)\n"
                                                  "target_precompile_headers(core PUBLIC <vector> PRIVATE pch.h)\n"
                                                  "add_executable(app)\n"
                                                  "target_precompile_headers(app REUSE_FROM core)\n"}})
                             .project;

    EXPECT_EQ(target(project, "core").declared.precompile_headers,
              (Values{{"<vector>", Visibility::Public}, {"pch.h", Visibility::Private}}));
    EXPECT_TRUE(target(project, "core").declared.precompile_reuse.empty());
    EXPECT_EQ(target(project, "app").declared.precompile_reuse, (Values{{"core", Visibility::None}}));
    EXPECT_TRUE(target(project, "app").declared.precompile_headers.empty());
}

TEST(StaticTargetSettings, TargetWithoutPrecompileHeadersCallHasNoHeaderAndNoReuse) {
    const auto settings = declared("add_executable(app main.cpp)\n"
                                   "target_compile_options(app PRIVATE -Wall)\n",
                                   "app");

    EXPECT_TRUE(settings.precompile_headers.empty());
    EXPECT_TRUE(settings.precompile_reuse.empty());
}

}  // namespace
}  // namespace agentic_cmake::loader
