#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "model/inherits_choices.h"
#include "model/presets_list_model.h"
#include "preset_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::preset_details_test;

namespace {

using Strings = std::vector<std::string>;

PresetEntry configure(const std::string& name, Json fields = Json::object()) {
    return entry(PresetKind::Configure, name, std::move(fields));
}

PresetEntry child_of(const std::string& name, Json inherits) {
    return configure(name, Json{{"inherits", std::move(inherits)}});
}

}  // namespace

TEST(OfferedParents, PresetItselfAndThePresetsThatInheritItAreNotOffered) {
    const std::vector<PresetEntry> entries{configure("base"), configure("p"), child_of("child", "p"),
                                           child_of("grandchild", "child"), configure("other")};
    EXPECT_EQ(offered_parents(entries, PresetKind::Configure, "p"), (Strings{"base", "other"}));
}

TEST(OfferedParents, HiddenPresetsAndPresetsOfIncludedFilesAreOfferedInTheOrderOfTheFiles) {
    const std::vector<PresetEntry> entries{configure("p"), configure("hidden", Json{{"hidden", true}}),
                                           entry(PresetKind::Configure, "included", Json::object(), IncludedFile)};
    EXPECT_EQ(offered_parents(entries, PresetKind::Configure, "p"), (Strings{"hidden", "included"}));
}

TEST(OfferedParents, PresetsOfAnotherKindAreNotOffered) {
    const std::vector<PresetEntry> entries{configure("p"), entry(PresetKind::Build, "dev"), configure("base")};
    EXPECT_EQ(offered_parents(entries, PresetKind::Configure, "p"), (Strings{"base"}));
}

TEST(OfferedParents, PresetThatInheritsThePresetThroughAListIsNotOffered) {
    const std::vector<PresetEntry> entries{configure("x"), configure("p"), child_of("child", Json{"x", "p"})};
    EXPECT_EQ(offered_parents(entries, PresetKind::Configure, "p"), (Strings{"x"}));
}

TEST(InheritsItems, CurrentParentsAreChecked) {
    EXPECT_EQ(inherits_items({"a", "b"}, {"a", "b", "c"}),
              (std::vector<InheritsItem>{{.name = "a", .checked = true},
                                         {.name = "b", .checked = true},
                                         {.name = "c", .checked = false}}));
}

TEST(InheritsItems, UnknownParentComesFirstChecked) {
    EXPECT_EQ(inherits_items({"zz", "a"}, {"a", "b"}),
              (std::vector<InheritsItem>{{.name = "zz", .checked = true},
                                         {.name = "a", .checked = true},
                                         {.name = "b", .checked = false}}));
}

TEST(ClickedParents, NewlyCheckedParentGoesLast) {
    EXPECT_EQ(clicked_parents({"a", "b"}, "c"), (Strings{"a", "b", "c"}));
}

TEST(ClickedParents, UncheckedParentLeavesAndTheOthersKeepTheirOrder) {
    EXPECT_EQ(clicked_parents({"a", "b", "c"}, "a"), (Strings{"b", "c"}));
}

TEST(InheritsValue, OneParentIsWrittenAsAString) {
    EXPECT_EQ(inherits_value({"a"}), std::optional<Json>{Json("a")});
}

TEST(InheritsValue, SeveralParentsAreWrittenAsAList) {
    EXPECT_EQ(inherits_value({"a", "b"}), std::optional<Json>{(Json{"a", "b"})});
}

TEST(InheritsValue, NoParentRemovesTheField) {
    EXPECT_EQ(inherits_value({}), std::nullopt);
}

TEST(InheritsChoices, ClicksFromOneParentDownToNoneRemoveTheField) {
    const Strings only_c = clicked_parents(clicked_parents({"a"}, "c"), "a");
    EXPECT_EQ(only_c, (Strings{"c"}));
    EXPECT_EQ(inherits_value(only_c), std::optional<Json>{Json("c")});
    EXPECT_EQ(inherits_value(clicked_parents(only_c, "c")), std::nullopt);
}
