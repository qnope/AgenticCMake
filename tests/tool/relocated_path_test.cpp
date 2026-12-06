#include <gtest/gtest.h>

#include "tool/relocated_path.h"

using agentic_cmake::tool::PathMove;
using agentic_cmake::tool::Relocation;
using agentic_cmake::tool::relocated_path;

namespace {

// The move of a target from `libs/foo` to `to`, with no disk move.
Relocation target_move(const char* to) {
    return Relocation{.old_folder = "libs/foo", .new_folder = to};
}

// The move of the folder `libs/foo` to `app/foo`, seen by a target of `folder` (inside or outside the moved folder).
Relocation folder_move(const char* folder, const char* new_folder) {
    return Relocation{.old_folder = folder,
                      .new_folder = new_folder,
                      .folder_moves = {PathMove{.from = "libs/foo", .to = "app/foo"}}};
}

// The move of a target from `libs/foo` to `app`, with the listed files `a.cpp` and `src/b.cpp` of `libs/foo`, whose
// file `a.cpp` moves with the target, and `src/b.cpp` too when `every_file_moves`.
Relocation target_move_with_folder_files(bool every_file_moves) {
    auto relocation = target_move("app");
    relocation.folder_files = {"libs/foo/a.cpp", "libs/foo/src/b.cpp"};
    relocation.file_moves = {PathMove{.from = "libs/foo/a.cpp", .to = "app/a.cpp"}};
    if (every_file_moves) {
        relocation.file_moves.push_back(PathMove{.from = "libs/foo/src/b.cpp", .to = "app/src/b.cpp"});
    }
    return relocation;
}

}  // namespace

TEST(RelocatedPath, AMovedFileKeepsItsRelativeText) {
    auto relocation = target_move("app");
    relocation.file_moves = {PathMove{.from = "libs/foo/src/a.cpp", .to = "app/src/a.cpp"}};

    EXPECT_EQ(relocated_path("src/a.cpp", relocation), "src/a.cpp");
}

TEST(RelocatedPath, AFileThatStaysGetsAPathFromTheNewFolder) {
    EXPECT_EQ(relocated_path("../shared/x.cpp", target_move("app/bar")), "../../libs/shared/x.cpp");
}

TEST(RelocatedPath, AFolderThatStaysKeepsTheCurrentSourceDirPrefix) {
    EXPECT_EQ(relocated_path("${CMAKE_CURRENT_SOURCE_DIR}/include", target_move("app")),
              "${CMAKE_CURRENT_SOURCE_DIR}/../libs/foo/include");
}

TEST(RelocatedPath, AMovedFileUnderTheCurrentSourceDirKeepsItsText) {
    auto relocation = target_move("app");
    relocation.file_moves = {PathMove{.from = "libs/foo/src/a.cpp", .to = "app/src/a.cpp"}};

    EXPECT_EQ(relocated_path("${CMAKE_CURRENT_SOURCE_DIR}/src/a.cpp", relocation),
              "${CMAKE_CURRENT_SOURCE_DIR}/src/a.cpp");
}

TEST(RelocatedPath, AnAbsolutePathIsUnchanged) {
    EXPECT_EQ(relocated_path("/usr/include/x", target_move("app")), "/usr/include/x");
}

TEST(RelocatedPath, APathStartingWithAnotherVariableIsUnchanged) {
    EXPECT_EQ(relocated_path("${PROJECT_SOURCE_DIR}/include", target_move("app")), "${PROJECT_SOURCE_DIR}/include");
}

TEST(RelocatedPath, AGeneratorExpressionIsUnchanged) {
    EXPECT_EQ(relocated_path("$<BUILD_INTERFACE:include>", target_move("app")), "$<BUILD_INTERFACE:include>");
}

TEST(RelocatedPath, TheTargetFolderStaysDotWhenEveryListedFileMovesWithTheTarget) {
    EXPECT_EQ(relocated_path(".", target_move_with_folder_files(true)), ".");
}

TEST(RelocatedPath, TheTargetFolderPointsBackWhenAListedFileStays) {
    EXPECT_EQ(relocated_path(".", target_move_with_folder_files(false)), "../libs/foo");
}

TEST(RelocatedPath, APathIntoAMovedFolderPointsToItsNewPlace) {
    EXPECT_EQ(relocated_path("libs/foo/x.cpp", folder_move("", "")), "app/foo/x.cpp");
}

TEST(RelocatedPath, APathBesideAMovedFolderIsUnchanged) {
    EXPECT_EQ(relocated_path("libs/bar/y.cpp", folder_move("", "")), "libs/bar/y.cpp");
}

TEST(RelocatedPath, APathOutOfAMovedFolderPointsToTheSameFolderFromTheNewPlace) {
    EXPECT_EQ(relocated_path("../common/include", folder_move("libs/foo", "app/foo")), "../../libs/common/include");
}

TEST(RelocatedPath, APathInsideAMovedFolderKeepsItsText) {
    EXPECT_EQ(relocated_path("x/a.cpp", folder_move("libs/foo/sub", "app/foo/sub")), "x/a.cpp");
}
