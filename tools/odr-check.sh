#!/usr/bin/env bash
# THE ODR CHECK (docs/goals/M97.md § M97j): every test executable (one a module, tests_<group>,
# build/odr/test-groups.txt) linked by GCC's link-time optimizer with -Werror=odr, so a type of one
# name defined two ways in two files of one program fails here instead of crashing a test in one
# build and not another. `nm` cannot see such a clash: only the optimizer, which holds every
# object's types at once, compares them. The build is the `odr` preset (GE_ODR_CHECK in the root
# CMakeLists.txt): this tree's code at -O0 in the optimizer's form, no program runs.
#
#   tools/odr-check.sh                      # every test executable, four links at a time
#   tools/odr-check.sh --groups=classic,net # those executables only (tests_classic, tests_net)
#   tools/odr-check.sh --batch=2            # fewer at once on a small disk
#
# Each batch's executables are deleted once linked, so the disk holds only the libraries and one
# batch. Writes build/odr/odr-report.txt (each clash: the type, where each definition is) and, in
# CI, the same into the job's summary. Exits 1 when a clash or any other build failure was found;
# every batch runs either way, so one round names every clash.
#
# ge:summary Every test executable linked by GCC's link-time optimizer with -Werror=odr:
# ge:summary a type defined two ways fails
# ge:keywords odr one-definition-rule lto wodr clash duplicate-type nightly link test-groups
# ge:skill build
set -uo pipefail

groups=""
batch=4
for arg in "$@"; do
  case "$arg" in
  --groups=*) groups="${arg#--groups=}" ;;
  --batch=*) batch="${arg#--batch=}" ;;
  -h | --help) sed -n '2,17p' "$0"; exit 0 ;;
  *) echo "odr-check: unknown argument '$arg'; next: tools/odr-check.sh --help" >&2; exit 2 ;;
  esac
done

cd "$(dirname "$0")/.."
dir=build/odr
log="$dir/odr-build.log"
report="$dir/odr-report.txt"

CXX="${CXX:-g++}" cmake --preset odr >/dev/null || {
  echo "odr-check: configuring the odr preset failed; next: run \`CXX=g++ cmake --preset odr\` and read its error" >&2
  exit 1
}
[ -s "$dir/test-groups.txt" ] || {
  echo "odr-check: $dir/test-groups.txt is empty, so there is no test executable to link; next: check GE_HOST_TOOLS is ON" >&2
  exit 1
}

mapfile -t exes < <(awk '{ print $2 }' "$dir/test-groups.txt" | sort -u)
if [ -n "$groups" ]; then
  mapfile -t exes < <(tr ',' '\n' <<<"$groups" | sed 's/^tests_//; s/^/tests_/' | sort -u)
fi

: >"$log"
status=0
echo "odr-check: ${#exes[@]} test executables, $batch at a time"
for ((i = 0; i < ${#exes[@]}; i += batch)); do
  part=("${exes[@]:i:batch}")
  echo "::group::odr-check: link $((i + 1))-$((i + ${#part[@]})) of ${#exes[@]}: ${part[*]}"
  ninja -C "$dir" -k 0 "${part[@]}" 2>&1 | tee -a "$log" | grep -E 'error:|FAILED:' || true
  [ "${PIPESTATUS[0]}" -eq 0 ] || status=1
  echo "::endgroup::"
  for e in "${part[@]}"; do rm -f "$dir/tests/$e"; done
done

# Each clash once: the type and the two places it is defined (GCC's error line and the note after
# it, as path:line), whichever executables met it and in whichever order.
awk '
  function place(s) { sub(/^(\.\.\/)+/, "", s); sub(/:$/, "", s); if (s ~ /:[0-9]+:[0-9]+$/) sub(/:[0-9]+$/, "", s); return s }
  /violates the C\+\+ One Definition Rule/ { where = place($1); type = $0; sub(/.*error: type /, "", type); sub(/ violates.*/, "", type); want = 1; next }
  want && /a different type is defined in another translation unit/ {
    other = place($1); want = 0
    if (other < where) { t = where; where = other; other = t }
    print type "  " where "  " other
  }
' "$log" | sort -u >"$report"
clashes=$(wc -l <"$report")

{
  if [ "$clashes" -gt 0 ]; then
    echo "### ODR check: $clashes type(s) defined two ways"
    echo
    echo '```'
    cat "$report"
    echo '```'
    echo
    echo 'Each line: the type, then its two definitions. Rename one, or keep one definition in a header both files include (the write-code lesson "two structs of one name in one namespace").'
  fi
  # Whatever else failed (a compile error, a link killed for memory): the steps and their errors.
  # Each failed step (ninja's FAILED: line) whose output names no ODR clash, or that was killed
  # (out of memory: its clashes may be unseen), with its first error.
  others=$(awk '
    function flush() { if (step != "" && (!odr || killed)) print step (first != "" ? "\n    " first : "") }
    /^FAILED: / { flush(); step = $2; odr = 0; killed = 0; first = ""; next }
    /^\[[0-9]+\/[0-9]+\] |^::/ { flush(); step = ""; next }
    step != "" && /One Definition Rule/ { odr = 1 }
    step != "" && /signal 9|Killed/ { killed = 1; first = $0 }
    step != "" && first == "" && /(error|fatal error|Killed)/ && !/^: &&/ { first = $0 }
    END { flush() }
  ' "$log" | head -40)
  if [ "$status" -ne 0 ] && [ -n "$others" ]; then
    echo "### ODR check: other build failures"
    echo
    echo '```'
    echo "$others"
    echo '```'
  elif [ "$clashes" -eq 0 ] && [ "$status" -eq 0 ]; then
    echo "### ODR check: ${#exes[@]} test executables linked, no type defined two ways"
  fi
} | tee "$dir/odr-summary.md"
[ -n "${GITHUB_STEP_SUMMARY:-}" ] && cat "$dir/odr-summary.md" >>"$GITHUB_STEP_SUMMARY"

if [ "$clashes" -gt 0 ] || [ "$status" -ne 0 ]; then
  echo "odr-check: failed (log $log, clashes $report); next: rename one definition of each type listed, then \`make odr-check ARGS=--groups=<group>\`" >&2
  exit 1
fi
