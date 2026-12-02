# Bug: fix-browse-dialogs

## Observed
Given the open project dialog on macOS, a click on the "Browse…" button of the CMakeLists.txt field opens nothing: the native file panel of `QFileDialog::getOpenFileName` does not show, while the Qt (non-native) dialog of the build folder "Browse…" does.
Given the build folder "Browse…" dialog opened before a CMakeLists.txt is chosen (the source is empty), the result is that every build folder is hidden: `build_folder_choice(<build folder>, {})` is `Rejected`, because no source matches its `CMAKE_HOME_DIRECTORY`.

## Behaviors
- B1: given the open project dialog, both "Browse…" buttons open the Qt (non-native) file dialog: `browse_dialog_options()` has `QFileDialog::DontUseNativeDialog`, and the CMakeLists.txt dialog uses it.
- B2: given an empty source (no CMakeLists.txt chosen yet), a folder with a `CMakeCache.txt` is `Selectable` in the build folder dialog, so it is shown and can be chosen; with a source, a build folder of another source stays `Rejected`.
- B3: given a build folder chosen while the CMakeLists.txt field does not name an existing file, the CMakeLists.txt field gets `<CMAKE_HOME_DIRECTORY>/CMakeLists.txt` of its cache (`cmake_lists_of_build_folder`), then the build folder field keeps the chosen folder; a folder without a cache gives nothing.

## Reproduced by
`BuildFolderFilter.AnyBuildFolderIsSelectableWithoutSource` in `tests/gui/build_folder_filter_test.cpp`: `build_folder_filter_test.cpp:48: Failure` (Rejected, expected Selectable).
`OpenProjectDialog.BrowseDialogsAreNotNative`, `OpenProjectDialog.BuildFolderGivesTheCMakeListsOfItsSource` and `OpenProjectDialog.FolderWithoutCacheGivesNoCMakeLists` in `tests/gui/open_project_dialog_test.cpp`: `error: 'browse_dialog_options' was not declared in this scope`, `error: 'cmake_lists_of_build_folder' was not declared in this scope`.

## Test command
`bash /home/claude/sync.sh && cmake --build /home/claude/build && cd /home/claude/build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure`
