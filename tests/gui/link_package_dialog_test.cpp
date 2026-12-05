#include <gtest/gtest.h>

#include "gui/link_package_dialog.h"

using namespace agentic_cmake::gui;

namespace {

LinkPackageFields typed_port(const std::string& port) {
    LinkPackageFields fields;
    fields.port = port;
    return fill_link_package(fields);
}

}  // namespace

TEST(LinkPackageFill, TypedPortFillsTheGuessedNameAndTarget) {
    const auto fields = typed_port("nlohmann-json");
    EXPECT_EQ(fields.port, "nlohmann-json");
    EXPECT_EQ(fields.find_package_name, "nlohmann_json");
    EXPECT_EQ(fields.imported_target, "nlohmann_json::nlohmann_json");
}

TEST(LinkPackageFill, MorePortTypedReplacesTheFieldsTheUserDidNotEdit) {
    auto fields = typed_port("nlohmann");
    fields.port = "nlohmann-json";
    fields = fill_link_package(fields);
    EXPECT_EQ(fields.find_package_name, "nlohmann_json");
    EXPECT_EQ(fields.imported_target, "nlohmann_json::nlohmann_json");
}

TEST(LinkPackageFill, TargetEditedByTheUserIsNoLongerFilled) {
    auto fields = typed_port("nlohmann-json");
    fields.imported_target = "nlohmann::json";
    fields.imported_target_edited = true;
    fields.port = "nlohmann-json-x";
    fields = fill_link_package(fields);
    EXPECT_EQ(fields.imported_target, "nlohmann::json");
    EXPECT_EQ(fields.find_package_name, "nlohmann_json_x");
}

TEST(LinkPackageFill, FindPackageNameEditedByTheUserIsNoLongerFilled) {
    auto fields = typed_port("qt");
    fields.find_package_name = "Qt6";
    fields.find_package_name_edited = true;
    fields.port = "qtbase";
    fields = fill_link_package(fields);
    EXPECT_EQ(fields.find_package_name, "Qt6");
    EXPECT_EQ(fields.imported_target, "qtbase::qtbase");
}

TEST(LinkPackageFill, FieldClearedByTheUserStaysEmpty) {
    auto fields = typed_port("fmt");
    fields.imported_target = "";
    fields.imported_target_edited = true;
    fields.port = "fmtx";
    EXPECT_EQ(fill_link_package(fields).imported_target, "");
}

TEST(LinkPackageFill, ErasedPortEmptiesTheFieldsTheUserDidNotEdit) {
    auto fields = typed_port("fmt");
    fields.port = "";
    fields = fill_link_package(fields);
    EXPECT_EQ(fields.find_package_name, "");
    EXPECT_EQ(fields.imported_target, "");
}

TEST(LinkPackageComplete, ThreeFilledFieldsAreComplete) {
    EXPECT_TRUE(link_package_complete(typed_port("fmt")));
}

TEST(LinkPackageComplete, EmptyPortIsNotComplete) {
    auto fields = typed_port("fmt");
    fields.port = "";
    EXPECT_FALSE(link_package_complete(fields));
}

TEST(LinkPackageComplete, EmptyFindPackageNameIsNotComplete) {
    auto fields = typed_port("fmt");
    fields.find_package_name = "";
    EXPECT_FALSE(link_package_complete(fields));
}

TEST(LinkPackageComplete, EmptyImportedTargetIsNotComplete) {
    auto fields = typed_port("fmt");
    fields.imported_target = "";
    EXPECT_FALSE(link_package_complete(fields));
}

TEST(LinkPackageComplete, BlankFieldIsNotComplete) {
    auto fields = typed_port("fmt");
    fields.imported_target = "   ";
    EXPECT_FALSE(link_package_complete(fields));
}

TEST(LinkPackageComplete, NoFieldIsNotComplete) {
    EXPECT_FALSE(link_package_complete(LinkPackageFields{}));
}
