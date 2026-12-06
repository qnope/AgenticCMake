#include "vcpkg/qt_ports.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

TEST(QtPorts, TheModulesAreListedInTheirOrder) {
    const std::vector<std::string> expected{"Core", "Gui",  "Widgets", "Network", "Sql",    "Concurrent",
                                            "Test", "Svg",  "Qml",     "Quick",   "Charts", "Multimedia"};
    EXPECT_EQ(vcpkg::qt_modules(), expected);
}

TEST(QtPorts, WidgetsIsTheWidgetsFeatureOfQtbase) {
    EXPECT_EQ(vcpkg::qt_port("Widgets"), (vcpkg::QtPort{"qtbase", "widgets"}));
}

TEST(QtPorts, TestIsTheTestlibFeatureOfQtbase) {
    EXPECT_EQ(vcpkg::qt_port("Test"), (vcpkg::QtPort{"qtbase", "testlib"}));
}

TEST(QtPorts, TheOtherModulesOfQtbaseAreTheirFeatures) {
    EXPECT_EQ(vcpkg::qt_port("Gui"), (vcpkg::QtPort{"qtbase", "gui"}));
    EXPECT_EQ(vcpkg::qt_port("Network"), (vcpkg::QtPort{"qtbase", "network"}));
    EXPECT_EQ(vcpkg::qt_port("Sql"), (vcpkg::QtPort{"qtbase", "sql"}));
    EXPECT_EQ(vcpkg::qt_port("Concurrent"), (vcpkg::QtPort{"qtbase", "concurrent"}));
}

TEST(QtPorts, CoreIsQtbaseWithNoFeature) {
    EXPECT_EQ(vcpkg::qt_port("Core"), (vcpkg::QtPort{"qtbase", ""}));
}

TEST(QtPorts, SvgIsTheQtsvgPort) {
    EXPECT_EQ(vcpkg::qt_port("Svg"), (vcpkg::QtPort{"qtsvg", ""}));
}

TEST(QtPorts, QmlAndQuickAreTheQtdeclarativePort) {
    EXPECT_EQ(vcpkg::qt_port("Qml"), (vcpkg::QtPort{"qtdeclarative", ""}));
    EXPECT_EQ(vcpkg::qt_port("Quick"), (vcpkg::QtPort{"qtdeclarative", ""}));
}

TEST(QtPorts, ChartsAndMultimediaAreTheirOwnPorts) {
    EXPECT_EQ(vcpkg::qt_port("Charts"), (vcpkg::QtPort{"qtcharts", ""}));
    EXPECT_EQ(vcpkg::qt_port("Multimedia"), (vcpkg::QtPort{"qtmultimedia", ""}));
}

TEST(QtPorts, AnUnknownModuleGivesNothing) {
    EXPECT_EQ(vcpkg::qt_port("Bluetooth"), std::nullopt);
    EXPECT_EQ(vcpkg::qt_port("widgets"), std::nullopt);
}

TEST(QtPorts, EveryListedModuleHasAPort) {
    for (const std::string& module : vcpkg::qt_modules()) {
        EXPECT_TRUE(vcpkg::qt_port(module).has_value()) << module;
    }
}
