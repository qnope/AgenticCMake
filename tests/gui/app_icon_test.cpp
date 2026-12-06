#include <gtest/gtest.h>

#include <QFile>
#include <QImageReader>
#include <QSize>

#include "gui/app_icon.h"

using agentic_cmake::gui::app_icon_files;

TEST(AppIcon, HasOnePngPerSizeFrom16To512SmallestFirst) {
    std::vector<int> sizes;
    for (const auto& file : app_icon_files()) {
        sizes.push_back(file.size);
    }
    EXPECT_EQ(sizes, (std::vector<int>{16, 24, 32, 48, 64, 128, 256, 512}));
}

TEST(AppIcon, EachFileIsALinkedResource) {
    for (const auto& file : app_icon_files()) {
        EXPECT_TRUE(file.path.startsWith(":/logo/")) << file.path.toStdString();
        EXPECT_TRUE(QFile::exists(file.path)) << file.path.toStdString();
    }
}

TEST(AppIcon, EachFileIsASquarePngOfItsSize) {
    for (const auto& file : app_icon_files()) {
        QImageReader reader{file.path};
        EXPECT_EQ(reader.format(), "png") << file.path.toStdString();
        EXPECT_EQ(reader.size(), QSize(file.size, file.size)) << file.path.toStdString();
    }
}
