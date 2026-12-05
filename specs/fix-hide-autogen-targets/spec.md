# Bug: fix-hide-autogen-targets

## Observed
Given a project whose targets use AUTOMOC / AUTOUIC / AUTORCC (the File API reply lists `<target>_autogen` and `<target>_autogen_timestamp_deps`, UTILITY targets with `"isGeneratorProvided" : true`), the result is that these targets are in the project model: the project tree and the graph show them next to each target, and the targets that depend on them list them as dependencies.

## Behaviors
- B1: given a File API reply with a target whose reply file has `"isGeneratorProvided" : true` (such as `app_autogen`), the result is a project without this target: it is in no directory, and no target lists it in its dependencies; the targets of the project are kept, a UTILITY target without the flag too.

## Reproduced by
`FileApiReply.QtAutogenTargetsAreLeftOut` in `tests/loader/file_api_reply_test.cpp`: `file_api_reply_test.cpp:262: Failure` (`project->find_target("app_autogen").has_value()` is true, expected false; 4 targets instead of 3; `app` depends on `{ "app_autogen", "core" }` instead of `{ "core" }`).

## Test command
`bash /home/claude/sync.sh && cmake --build /home/claude/build && cd /home/claude/build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure -j4`
