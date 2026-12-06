#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "model/project.h"
#include "model/transitive_reduction.h"

using namespace agentic_cmake::model;

namespace {

using Links = std::vector<std::pair<std::string, std::vector<std::string>>>;

// A project of one directory whose targets have the given dependencies, in that order.
Project make_project(const Links& links) {
    Directory directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {}, .targets = {}};
    std::vector<Target> targets;
    for (const auto& [name, dependencies] : links) {
        directory.targets.push_back(name);
        targets.push_back(Target{.name = name, .type = TargetType::StaticLibrary, .directory = 0,
                                 .dependencies = dependencies});
    }
    return Project{{directory}, std::move(targets)};
}

std::vector<std::string> dependencies_of(const Project& project, const std::string& name) {
    return project.find_target(name)->dependencies;
}

bool depends_on(const Project& project, const std::string& name, const std::string& dependency) {
    return std::ranges::contains(dependencies_of(project, name), dependency);
}

std::vector<std::string> target_names(const Project& project) {
    std::vector<std::string> names;
    for (const auto& target : project.targets()) {
        names.push_back(target.name);
    }
    return names;
}

}  // namespace

TEST(TransitiveReduction, DropsADependencyReachedThroughAnotherOne) {
    const auto project = make_project({{"app", {"lib_b", "lib_c"}}, {"lib_b", {"lib_c"}}, {"lib_c", {}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "app"), std::vector<std::string>{"lib_b"});
    EXPECT_EQ(dependencies_of(result, "lib_b"), std::vector<std::string>{"lib_c"});
    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib_b", "lib_c"}));
    EXPECT_EQ(result.directories().at(0).targets, (std::vector<std::string>{"app", "lib_b", "lib_c"}));
}

TEST(TransitiveReduction, DropsTheDependenciesReachedThroughALongerChain) {
    const auto project =
        make_project({{"a", {"b", "c", "d"}}, {"b", {"c", "d"}}, {"c", {"d"}}, {"d", {}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "a"), std::vector<std::string>{"b"});
    EXPECT_EQ(dependencies_of(result, "b"), std::vector<std::string>{"c"});
    EXPECT_EQ(dependencies_of(result, "c"), std::vector<std::string>{"d"});
}

TEST(TransitiveReduction, KeepsTheDependenciesThatNoOtherPathReachesInTheirOrder) {
    const auto project = make_project({{"app", {"lib_b", "lib_c"}}, {"lib_b", {}}, {"lib_c", {}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "app"), (std::vector<std::string>{"lib_b", "lib_c"}));
}

TEST(TransitiveReduction, KeepsADependencyOnANameThatIsNotATarget) {
    const auto project = make_project({{"app", {"m", "lib_b"}}, {"lib_b", {}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "app"), (std::vector<std::string>{"m", "lib_b"}));
}

TEST(TransitiveReduction, NeverDropsADependencyOnANameThatIsNotATarget) {
    const auto project = make_project({{"app", {"lib_b", "m"}}, {"lib_b", {"m"}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "app"), (std::vector<std::string>{"lib_b", "m"}));
    EXPECT_EQ(dependencies_of(result, "lib_b"), std::vector<std::string>{"m"});
}

TEST(TransitiveReduction, ANameThatIsNotATargetLinksNothing) {
    const auto project = make_project({{"app", {"lib_b", "lib_c"}}, {"lib_b", {"m"}}, {"lib_c", {}}});
    // m is not a target, so it links nothing: lib_b does not reach lib_c through m.

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(dependencies_of(result, "app"), (std::vector<std::string>{"lib_b", "lib_c"}));
    EXPECT_EQ(dependencies_of(result, "lib_b"), std::vector<std::string>{"m"});
}

TEST(TransitiveReduction, KeepsTheArrowsOfACycleAndALinkToWhatItReaches) {
    const auto project = make_project({{"a", {"b", "c"}}, {"b", {"a", "c"}}, {"c", {}}});

    const auto result = without_transitive_dependencies(project);

    EXPECT_TRUE(depends_on(result, "a", "b"));
    EXPECT_TRUE(depends_on(result, "b", "a"));
    EXPECT_TRUE(depends_on(result, "a", "c") || depends_on(result, "b", "c"));
}

TEST(TransitiveReduction, KeepsTheOtherFieldsOfTheTargets) {
    auto links = make_project({{"app", {"lib_b", "lib_c"}}, {"lib_b", {"lib_c"}}, {"lib_c", {}}}).targets();
    links.at(0).definition_line = 7;
    links.at(2).external = true;
    const Project project{{Directory{.source_path = ".", .targets = {"app", "lib_b", "lib_c"}}}, links};

    const auto result = without_transitive_dependencies(project);

    EXPECT_EQ(result.find_target("app")->definition_line, 7);
    EXPECT_TRUE(result.find_target("lib_c")->external);
    EXPECT_EQ(result.find_target("app")->type, TargetType::StaticLibrary);
}

TEST(TransitiveReduction, KeepsTheDeclaredOptions) {
    const auto links = make_project({{"app", {"core"}}, {"core", {}}});
    const std::vector<DeclaredOption> options{{.name = "ENABLE_TESTS", .help = "Build the tests"}};
    const Project project{links.directories(), links.targets(), {}, {}, {}, options};

    EXPECT_EQ(without_transitive_dependencies(project).options(), options);
}
