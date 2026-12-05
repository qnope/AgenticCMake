#!/bin/bash
# usage: run.sh
. ~/tools/env.sh
T=/tmp/t10-real; B=$T/b/t10real; O=$T/out3; E=$T/edits3
rm -rf $E; mkdir -p $E $O
$B show $T/fixture/CMakePresets.json $O configure cfg-base configure cfg build build-base build child build inc-build > $O/fixture-show.txt 2>&1
RO=1 $B show $T/fixture/CMakePresets.json $O build child build inc-build > $O/fixture-readonly.txt 2>&1
$B show $T/repo/CMakePresets.json $O configure test configure base build debug test test package release workflow debug > $O/repo-show.txt 2>&1
edit() { # name srcdir kind preset label value
  local n=$1 src=$2; shift 2
  mkdir -p $E/$n; cp -r $src/. $E/$n/
  echo "### $n: $*"
  $B edit $src/CMakePresets.json $E/$n/CMakePresets.json "$@" 2>/dev/null | grep -v locale
  echo "exit=$?"
  diff -u $src/CMakePresets.json $E/$n/CMakePresets.json > $E/$n/diff.txt
  echo "diff lines: $(grep -c '^[-+][^-+]' $E/$n/diff.txt)"
  (cd $E/$n && cmake --list-presets=all > list.out 2> list.err; echo "cmake --list-presets=all exit=$?"; cat list.err)
}
F=$T/fixture; R=$T/repo
{
edit a1-jobs $F build child jobs 8
edit a1-jobs-empty $F build child jobs ""
edit jobs-bad $F build child jobs abc
edit targets $F build child targets " all ; install ;; "
edit clean $F build child cleanFirst CHECK
edit cfgpreset-inc $F build child configurePreset inc-cfg
edit cachevar-typed $F configure cfg CMAKE_BUILD_TYPE Release
edit cachevar-own-empty $F configure cfg OWN ""
edit env-override $F configure cfg FOO baz
edit cfg-hidden $F configure cfg hidden CHECK
edit repo-inherits-same $R configure test inherits base
edit repo-inherits-spaces $R configure test inherits " base ; "
edit repo-configs-same $R package release configurations Release
edit repo-configs-spaces $R package release configurations "Release; Debug"
edit repo-configs-empty-entries $R package release configurations ";Release;;Debug;"
edit repo-hidden-same $R configure base hidden CHECK
edit repo-execjobs-empty $R test test execution.jobs ""
edit repo-test-execjobs $R test test execution.jobs 4
edit repo-test-filter $R test test filter.include.name "^Foo"
edit repo-test-uncheck $R test test output.outputOnFailure UNCHECK
edit repo-pkg-gens $R package release generators "TGZ;ZIP"
edit repo-wf-display $R workflow debug displayName "Debug WF"
edit repo-same-value $R configure test displayName "Debug with ASan + UBSan"
edit repo-cfg-binarydir $R configure test binaryDir "\${sourceDir}/out"
edit repo-displayname-same-inherited $R build debug configurePreset debug
} > $O/edits.txt 2>&1
