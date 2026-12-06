#include "vcpkg/manifest_features.h"

#include <gtest/gtest.h>

#include <string>

namespace {

const std::string StringEntryManifest = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    "qtbase"
  ]
}
)";

const std::string WidgetsManifest = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    {
      "name": "qtbase",
      "features": [
        "widgets"
      ]
    }
  ]
}
)";

const std::string WidgetsNetworkManifest = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    {
      "name": "qtbase",
      "features": [
        "widgets",
        "network"
      ]
    },
    "zlib"
  ]
}
)";

} // namespace

TEST(ManifestFeatures, AFeatureTurnsAStringEntryIntoAnObjectEntry) {
    EXPECT_EQ(vcpkg::add_port_features(StringEntryManifest, "qtbase", {"widgets"}), WidgetsManifest);
}

TEST(ManifestFeatures, AFeatureAlreadyThereChangesNothing) {
    EXPECT_EQ(vcpkg::add_port_features(WidgetsManifest, "qtbase", {"widgets"}), WidgetsManifest);
}

TEST(ManifestFeatures, ANewFeatureIsAppendedToTheObjectEntry) {
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    {
      "name": "qtbase",
      "features": [
        "widgets",
        "network"
      ]
    }
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port_features(WidgetsManifest, "qtbase", {"network", "widgets"}), expected);
}

TEST(ManifestFeatures, AMissingPortIsAddedAsAnObjectEntry) {
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    {
      "name": "qtbase",
      "features": [
        "widgets"
      ]
    }
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port_features(R"({"name": "app", "dependencies": ["fmt"]})", "qtbase", {"widgets"}),
              expected);
}

TEST(ManifestFeatures, AMissingPortWithNoFeatureIsAddedAsAString) {
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    "qtbase"
  ]
}
)";
    EXPECT_EQ(vcpkg::add_port_features(R"({"name": "app", "dependencies": ["fmt"]})", "qtbase", {}), expected);
}

TEST(ManifestFeatures, RemovingAFeatureKeepsTheOthersAndTheOrder) {
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    {
      "name": "qtbase",
      "features": [
        "network"
      ]
    },
    "zlib"
  ]
}
)";
    EXPECT_EQ(vcpkg::remove_port_features(WidgetsNetworkManifest, "qtbase", {"widgets"}), expected);
}

TEST(ManifestFeatures, RemovingTheLastFeatureGivesTheNameAlone) {
    const std::string expected = R"({
  "name": "app",
  "dependencies": [
    "fmt",
    "qtbase",
    "zlib"
  ]
}
)";
    EXPECT_EQ(vcpkg::remove_port_features(WidgetsNetworkManifest, "qtbase", {"network", "widgets"}), expected);
}

TEST(ManifestFeatures, AnObjectEntryKeepsItsOtherKeysWhenItLosesItsFeatures) {
    const std::string manifest = R"({
  "dependencies": [
    {
      "name": "qtbase",
      "features": [
        "widgets"
      ],
      "platform": "linux"
    }
  ]
}
)";
    const std::string expected = R"({
  "dependencies": [
    {
      "name": "qtbase",
      "platform": "linux"
    }
  ]
}
)";
    EXPECT_EQ(vcpkg::remove_port_features(manifest, "qtbase", {"widgets"}), expected);
}

TEST(ManifestFeatures, RemovingAFeatureOfAMissingPortChangesNothing) {
    EXPECT_EQ(vcpkg::remove_port_features(StringEntryManifest, "qtsvg", {"widgets"}), StringEntryManifest);
    EXPECT_EQ(vcpkg::remove_port_features(StringEntryManifest, "qtbase", {"widgets"}), StringEntryManifest);
}

TEST(ManifestFeatures, AnInvalidManifestIsReported) {
    EXPECT_FALSE(vcpkg::add_port_features("{", "qtbase", {"widgets"}).has_value());
    EXPECT_FALSE(vcpkg::remove_port_features("[]", "qtbase", {"widgets"}).has_value());
}

// A1: Widgets then Network added to "qtbase", then both removed.
TEST(ManifestFeatures, QtModulesAddedThenRemovedGiveTheStringEntryBack) {
    const std::string with_widgets = vcpkg::add_port_features(StringEntryManifest, "qtbase", {"widgets"}).value();
    const std::string with_both = vcpkg::add_port_features(with_widgets, "qtbase", {"network"}).value();
    EXPECT_NE(with_both.find(R"("widgets",
        "network")"),
              std::string::npos)
        << with_both;
    const std::string without_widgets = vcpkg::remove_port_features(with_both, "qtbase", {"widgets"}).value();
    EXPECT_EQ(vcpkg::remove_port_features(without_widgets, "qtbase", {"network"}), StringEntryManifest);
}
