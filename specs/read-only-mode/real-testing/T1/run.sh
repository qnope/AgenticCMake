#!/bin/bash
# Runs the expand program on each case; prints the command, the output and the exit code.
X=${1:-/tmp/rt-T1/expand}
run() { printf '%s' "\$ expand"; printf " '%s'" "$@"; echo; "$X" "$@"; echo "exit=$?"; }
run '${A}/${A_${B}}/${MISSING}!' A=x B=1 A_1=y
run '${A}' A=x
run 'no reference here' A=x
run '${A}-${B}' A=x B=1
run '${A_${B}}' B=1 A_1=y
run 'pre${MISSING}post' A=x
run '$x $ ${A}$' A=x
run '${A' A=x
run '${A}${' A=x
run '${${N}}' N=A A=deep
run '${A_${B_${C}}}' C=2 B_2=1 A_1=z
run '${}' A=x
run '${A}' 'A=a;b'
run '' A=x
run '$${A}' A=x
run '${A} ${A}' 'A=${B}' B=never
