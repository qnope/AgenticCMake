#include <vector>

#include <gtest/gtest.h>

#include "model/disk_moves.h"
#include "model/pending_project.h"

using namespace agentic_cmake::model;

namespace {

using Moves = std::vector<DiskMove>;

DiskMove file_move(const char* from, const char* to) {
    return {.kind = MoveKind::File, .from = from, .to = to};
}

DiskMove folder_move(const char* from, const char* to) {
    return {.kind = MoveKind::Folder, .from = from, .to = to};
}

}  // namespace

TEST(DiskMoves, FirstMoveIsKept) {
    EXPECT_EQ(with_disk_move({}, file_move("a.cpp", "b/a.cpp")), (Moves{file_move("a.cpp", "b/a.cpp")}));
}

TEST(DiskMoves, SecondMoveOfTheSameFileChainsIntoOneMove) {
    const Moves pending{file_move("a.cpp", "b/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, file_move("b/a.cpp", "c/a.cpp")), (Moves{file_move("a.cpp", "c/a.cpp")}));
}

TEST(DiskMoves, FileMovedBackLeavesNoMove) {
    const Moves pending{file_move("a.cpp", "b/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, file_move("b/a.cpp", "a.cpp")), Moves{});
}

TEST(DiskMoves, SecondMoveOfTheSameFolderChainsIntoOneFolderMove) {
    const Moves pending{folder_move("libs/foo", "app/foo")};
    EXPECT_EQ(with_disk_move(pending, folder_move("app/foo", "tools/foo")),
              (Moves{folder_move("libs/foo", "tools/foo")}));
}

TEST(DiskMoves, FolderMovedBackLeavesNoMove) {
    const Moves pending{folder_move("libs/foo", "app/foo")};
    EXPECT_EQ(with_disk_move(pending, folder_move("app/foo", "libs/foo")), Moves{});
}

TEST(DiskMoves, UnrelatedMovesAreKeptInOrder) {
    const Moves pending{file_move("a.cpp", "b/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, file_move("x.cpp", "y/x.cpp")),
              (Moves{file_move("a.cpp", "b/a.cpp"), file_move("x.cpp", "y/x.cpp")}));
}

TEST(DiskMoves, FolderMoveCarriesTheFileMovedIntoIt) {
    const Moves pending{file_move("libs/foo/a.cpp", "libs/foo/x/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, folder_move("libs/foo", "app/foo")),
              (Moves{file_move("libs/foo/a.cpp", "app/foo/x/a.cpp"), folder_move("libs/foo", "app/foo")}));
}

TEST(DiskMoves, FolderMoveDoesNotCarryAFileOfAFolderWithTheSamePrefix) {
    const Moves pending{file_move("a.cpp", "libs/foobar/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, folder_move("libs/foo", "app/foo")),
              (Moves{file_move("a.cpp", "libs/foobar/a.cpp"), folder_move("libs/foo", "app/foo")}));
}

TEST(DiskMoves, FileMovedOutOfAMovedFolderStartsFromItsPlaceBeforeTheMoves) {
    const Moves pending{folder_move("libs/foo", "app/foo")};
    EXPECT_EQ(with_disk_move(pending, file_move("app/foo/a.cpp", "other/a.cpp")),
              (Moves{folder_move("libs/foo", "app/foo"), file_move("libs/foo/a.cpp", "other/a.cpp")}));
}

TEST(DiskMoves, FolderMovedAgainKeepsTheFileMovedOutOfIt) {
    Moves moves = with_disk_move({}, folder_move("libs/foo", "app/foo"));
    moves = with_disk_move(moves, file_move("app/foo/a.cpp", "other/a.cpp"));
    moves = with_disk_move(moves, folder_move("app/foo", "tools/foo"));
    EXPECT_EQ(moves, (Moves{folder_move("libs/foo", "tools/foo"), file_move("libs/foo/a.cpp", "other/a.cpp")}));
}

TEST(DiskMoves, FileMovedBackIntoItsMovedFolderLeavesOnlyTheFolderMove) {
    const Moves pending{folder_move("libs/foo", "app/foo"), file_move("libs/foo/a.cpp", "other/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, file_move("other/a.cpp", "app/foo/a.cpp")),
              (Moves{folder_move("libs/foo", "app/foo")}));
}

TEST(DiskMoves, FileMovedToTheOldPlaceOfItsMovedFolderIsKept) {
    const Moves pending{folder_move("libs/foo", "app/foo"), file_move("libs/foo/a.cpp", "other/a.cpp")};
    EXPECT_EQ(with_disk_move(pending, file_move("other/a.cpp", "libs/foo/a.cpp")),
              (Moves{folder_move("libs/foo", "app/foo"), file_move("libs/foo/a.cpp", "libs/foo/a.cpp")}));
}

TEST(DiskMoves, FolderMoveGoesBeforeTheFolderMovedIntoIt) {
    const Moves pending{folder_move("libs/bar", "libs/foo/bar")};
    EXPECT_EQ(with_disk_move(pending, folder_move("libs/foo", "app/foo")),
              (Moves{folder_move("libs/foo", "app/foo"), folder_move("libs/bar", "app/foo/bar")}));
}

TEST(PendingProjectDiskMoves, DefaultPendingProjectHasNoDiskMove) {
    EXPECT_TRUE(PendingProject{}.disk_moves.empty());
}

TEST(PendingProjectDiskMoves, PendingProjectsWithOtherDiskMovesAreNotEqual) {
    PendingProject moved{};
    moved.disk_moves = {file_move("a.cpp", "b/a.cpp")};
    EXPECT_NE(moved, PendingProject{});
    EXPECT_EQ(moved, moved);
}
