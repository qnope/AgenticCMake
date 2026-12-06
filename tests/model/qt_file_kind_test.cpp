#include <gtest/gtest.h>

#include "model/qt_file_kind.h"

using namespace agentic_cmake::model;

TEST(QtFileKind, UiFileIsAForm) {
    EXPECT_EQ(qt_file_kind("a.ui"), QtFileKind::Form);
}

TEST(QtFileKind, UpperCaseUiExtensionInAFolderIsAForm) {
    EXPECT_EQ(qt_file_kind("dir/B.UI"), QtFileKind::Form);
    EXPECT_EQ(qt_file_kind("forms/Main.UI"), QtFileKind::Form);
}

TEST(QtFileKind, QrcFileIsAResourceWhateverTheCase) {
    EXPECT_EQ(qt_file_kind("res.qrc"), QtFileKind::Resource);
    EXPECT_EQ(qt_file_kind("R.QRC"), QtFileKind::Resource);
}

TEST(QtFileKind, OtherFilesAreOther) {
    EXPECT_EQ(qt_file_kind("main.cpp"), QtFileKind::Other);
    EXPECT_EQ(qt_file_kind("ui"), QtFileKind::Other);
    EXPECT_EQ(qt_file_kind("a.ui.bak"), QtFileKind::Other);
    EXPECT_EQ(qt_file_kind(""), QtFileKind::Other);
}
