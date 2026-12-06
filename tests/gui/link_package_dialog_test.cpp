#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "gui/link_package_dialog.h"
#include "gui/qt_modules_model.h"
#include "vcpkg/qt_ports.h"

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

TEST(LinkPackageMode, FieldsAreInVcpkgModeByDefault) {
    EXPECT_EQ(LinkPackageFields{}.mode, LinkPackageMode::Vcpkg);
}

TEST(LinkPackageMode, VcpkgModeFieldsAreTheFieldsOfToday) {
    const auto fields = typed_port("nlohmann-json");
    EXPECT_EQ(fields.mode, LinkPackageMode::Vcpkg);
    EXPECT_EQ(fields.find_package_name, "nlohmann_json");
    EXPECT_EQ(fields.imported_target, "nlohmann_json::nlohmann_json");
    EXPECT_TRUE(fields.qt_modules.empty());
}

TEST(LinkPackageMode, VcpkgModeCompletenessIgnoresTheQtModules) {
    auto fields = typed_port("fmt");
    fields.qt_modules = {"Widgets"};
    EXPECT_TRUE(link_package_complete(fields));
    fields.port = "";
    EXPECT_FALSE(link_package_complete(fields));
}

TEST(LinkPackageQtMode, AlsoAddToVcpkgIsUncheckedByDefault) {
    EXPECT_FALSE(LinkPackageFields{}.add_to_vcpkg);
}

TEST(LinkPackageQtMode, NoModuleCheckedIsNotComplete) {
    const QtModulesModel modules;
    EXPECT_FALSE(link_package_complete(qt_module_fields(modules, false)));
}

TEST(LinkPackageQtMode, OneModuleCheckedIsComplete) {
    QtModulesModel modules;
    modules.setData(modules.index(0), Qt::Checked, Qt::CheckStateRole);
    EXPECT_TRUE(link_package_complete(qt_module_fields(modules, false)));
}

TEST(LinkPackageQtMode, FieldsGiveTheQtModeTheCheckedModulesInListOrderAndNoVcpkg) {
    QtModulesModel modules;
    const auto modules_list = vcpkg::qt_modules();
    const auto row_of = [&](const std::string& name) {
        const auto found = std::ranges::find(modules_list, name);
        return modules.index(static_cast<int>(found - modules_list.begin()));
    };
    modules.setData(row_of("Network"), Qt::Checked, Qt::CheckStateRole);
    modules.setData(row_of("Widgets"), Qt::Checked, Qt::CheckStateRole);
    const auto fields = qt_module_fields(modules, false);
    EXPECT_EQ(fields.mode, LinkPackageMode::Qt);
    EXPECT_EQ(fields.qt_modules, (std::vector<std::string>{"Widgets", "Network"}));
    EXPECT_FALSE(fields.add_to_vcpkg);
}

TEST(LinkPackageQtMode, AlsoAddToVcpkgIsGivenBackInTheFields) {
    QtModulesModel modules;
    modules.setData(modules.index(0), Qt::Checked, Qt::CheckStateRole);
    EXPECT_TRUE(qt_module_fields(modules, true).add_to_vcpkg);
}
