#!/usr/bin/env bash
# The build targets that hold the named CTest cases: a module's test files share one executable,
# tests_<group>, and each file is its own case (tests/CMakeLists.txt writes the map,
# build/<preset>/test-groups.txt, "<topic>_test tests_<group>"); the labs' smoke slices are the
# labs executable; any other name is its own target. One target a line, each once.
#
#   tools/test-targets.sh build/debug core_math_test labs_smoke_3   # tests_core, labs
#
# ge:summary The build targets (module test executables, labs) that hold named CTest cases
# ge:keywords test targets groups test-groups ctest executable module make-test precheck
# ge:skill testing
set -euo pipefail
build="${1:?usage: tools/test-targets.sh <build dir> <test>...}"
shift
map="$build/test-groups.txt"
[[ -f "$map" ]] || map=/dev/null
printf '%s\n' "$@" | awk 'NR == FNR { group[$1] = $2; next }
  /^labs_smoke/ { print "labs"; next }
  $0 != "" { print ($0 in group) ? group[$0] : $0 }' "$map" - | sort -u
