#!/bin/bash
# Compares evaluate_condition with real CMake 4.5 on each line of conditions.txt.
# Unknown variables (WIN32, CMAKE_SYSTEM_NAME, Foo_FOUND, UNKNOWN_VAR, X, foo...) are given several
# values in CMake: a decided result must hold for all of them.
D=$(dirname "$(realpath "$0")")
T=$(mktemp -d)
i=0
while IFS= read -r c; do
  { cat "$D/known.cmake"; echo "if($c)"; } > "$T/in.cmake"
  ours=$(/tmp/rt-t3/eval_conditions "$T/in.cmake" 2>&1 | awk '{print $2}' | head -1)
  res=""
  for variant in unset on off linux; do
    { echo "cmake_minimum_required(VERSION 4.5)"; cat "$D/known.cmake"
      for u in WIN32 CMAKE_SYSTEM_NAME Foo_FOUND UNKNOWN_VAR X foo x_y Bar lowerunknown a b y x; do
        case $variant in unset) echo "unset($u)";; on) echo "set($u ON)";; off) echo "set($u OFF)";; linux) echo "set($u Linux)";; esac
      done
      echo "if($c)"; echo 'message("R TRUE")'; echo "else()"; echo 'message("R FALSE")'; echo "endif()"; } > "$T/s.cmake"
    out=$(cd $T && ~/tools/bin/cmake -P s.cmake 2>&1)
    r=$(echo "$out" | grep -o 'R [A-Z]*' | cut -c3-); [ -z "$r" ] && r=ERROR
    res="$res $r"
  done
  uniq=$(echo $res | tr ' ' '\n' | sort -u | tr '\n' ' ')
  verdict=ok
  if [ "$ours" != UNDECIDED ]; then
    for r in $res; do [ "$r" != "$ours" ] && verdict=MISMATCH; done
  else
    [ "$(echo $uniq | wc -w)" = 1 ] && [ "$uniq" != "ERROR " ] && verdict=undecided-but-cmake-constant
  fi
  printf '%-48s ours=%-10s cmake[unset,on,off,linux]=%-28s %s\n' "if($c)" "$ours" "$res" "$verdict"
done < "${1:-$D/conditions.txt}"
rm -rf "$T"
