# Bug: fix-windows-tests

## Observed
Given the test suite run on Windows (CI job `cmake (windows-latest, test-windows)`, MSVC, Visual Studio generator by default), the result is 10 failing tests that pass on Linux and macOS:
- the File API reply errors name the file with mixed separators (`...\agentic_cmake_malformed_target\.cmake/api/v1/reply\target-core-....json`);
- a loaded project lists the target `ZERO_CHECK` among the dependencies of `app` (`{"greet", "ZERO_CHECK"}`);
- running a command that exits with 0 (`cmd /c "echo fine && exit 0"`) is reported as a failure.

## Behaviors
- B1: given a malformed or wrongly shaped File API reply file on Windows, the result is an error "Malformed File API file <path>" whose path is the same string as `(build / <relative reply path>).string()`, with one kind of separator.
- B2: given a project configured on Windows (where cmake may add the generator's utility targets `ZERO_CHECK`, `ALL_BUILD`, `INSTALL`, `RUN_TESTS`, ...), the result is that the loaded project's targets and dependencies hold only the project's own targets: `app` depends on `{"greet"}`.
- B3: given a configure command that exits with 0 on Windows, the result is success with its output (`echo fine && exit 0` gives a value containing `fine`).

## Reproduced by
Windows CI run of PR #3, job `cmake (windows-latest, test-windows)`: "94% tests passed, 10 tests failed out of 157":
- `FileApiReply.MalformedTargetNamesTheFile`, `TargetOfWrongShapeNamesTheFileWithoutRawException`, `CodemodelOfWrongShapeNamesTheFileWithoutRawException`, `IndexOfWrongShapeNamesTheFileWithoutRawException`, `DirectoryWithParentOutOfRangeNamesTheCodemodelFile`, `DirectoryWithChildOutOfRangeNamesTheCodemodelFile` in `tests/cmake/file_api_reply_test.cpp`: `Which is: "Malformed File API file C:\\...\\.cmake/api/v1/reply\\codemodel-v2-....json"` vs `"...\\.cmake/api/v1/reply/codemodel-v2-....json"`
- `ProjectLoader.ValidBuildFolderGiven`, `NoBuildFolderReusesValidDefault`, `NoBuildFolderConfiguresSourceBuild` in `tests/model/project_loader_test.cpp`: `project.find_target("app")->dependencies Which is: { "greet", "ZERO_CHECK" }`
- `ConfigureRunner.ZeroExitIsSuccessWithOutput` in `tests/cmake/configure_runner_test.cpp(53)`: `Value of: result.has_value() Actual: false Expected: true`
The full log is in the CI run; these tests cannot run locally (no Windows machine).

## Test command
`cmake --workflow --preset test`
