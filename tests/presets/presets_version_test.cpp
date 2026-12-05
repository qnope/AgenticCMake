#include "presets/presets_version.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace presets = agentic_cmake::presets;

TEST(PresetsVersion, EachKeyNeedsTheVersionThatIntroducedIt) {
    EXPECT_EQ(presets::version_needed_by("configurePresets"), 1);
    EXPECT_EQ(presets::version_needed_by("buildPresets"), 2);
    EXPECT_EQ(presets::version_needed_by("testPresets"), 2);
    EXPECT_EQ(presets::version_needed_by("toolchainFile"), 3);
    EXPECT_EQ(presets::version_needed_by("condition"), 3);
    EXPECT_EQ(presets::version_needed_by("include"), 4);
    EXPECT_EQ(presets::version_needed_by("packagePresets"), 6);
    EXPECT_EQ(presets::version_needed_by("workflowPresets"), 6);
    EXPECT_EQ(presets::version_needed_by("binaryDir"), 1);
}

TEST(PresetsVersion, AnOlderVersionIsRaised) {
    const presets::Json root = presets::Json::parse(R"({"version": 2, "configurePresets": []})");

    const presets::Json raised = presets::with_version_at_least(root, 3);

    EXPECT_EQ(raised.dump(), R"({"version":3,"configurePresets":[]})");
}

TEST(PresetsVersion, AHighEnoughVersionIsKept) {
    const presets::Json root = presets::Json::parse(R"({"version": 8, "configurePresets": []})");

    EXPECT_EQ(presets::with_version_at_least(root, 6), root);
}

TEST(PresetsVersion, AMissingVersionIsAddedFirst) {
    const presets::Json root = presets::Json::parse(R"({"configurePresets": []})");

    EXPECT_EQ(presets::with_version_at_least(root, 2).dump(), R"({"version":2,"configurePresets":[]})");
}
