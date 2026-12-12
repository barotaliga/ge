#!/usr/bin/env bash
# The whole test suite on a disk too small for every test executable at once: everything but the
# tests is built first, then the tests are built, run and deleted a batch at a time, and the tests
# no batch named (the labs' smoke runs and the like) run last. CI's debug row needs it: its 1,200
# ASan executables come to about 100 GB together, more than the runner's disk.
#
#   tools/test-batches.sh <preset> <batch-size> [wrapper...]
#   tools/test-batches.sh debug 150 xvfb-run -a    # each ctest run under the wrapper
#   TEST_BATCHES_SKIP='^labs_smoke_' tools/test-batches.sh debug 200   # the labs' smoke run elsewhere
#
# TEST_BATCHES_SKIP is a regex of the leftover tests (those no batch named) that this run leaves
# out because another job runs them: CI's debug row hands its labs' smoke slices to four jobs of
# their own (.github/workflows/ci.yml), which a single job could not fit in its time limit.
#
# Exits non-zero when any build or any test failed; every batch runs either way, so one round
# names every failure.
#
# ge:summary The test suite built, run and deleted a batch at a time, for a disk too small for all
# ge:keywords test batches disk ctest debug asan ci executables delete
# ge:skill build testing
set -uo pipefail

preset="${1:?usage: tools/test-batches.sh <preset> <batch-size> [wrapper...]}"
size="${2:?usage: tools/test-batches.sh <preset> <batch-size> [wrapper...]}"
shift 2
dir="build/$preset"
status=0

# Everything but the tests' executables (the Makefile's build-lean rule).
ninja -C "$dir" -t targets all | awk -F': ' \
  '$2 ~ /^(C|CXX)_COMPILER|_LIBRARY_LINKER/ { print $1 } $2 ~ /_EXECUTABLE_LINKER/ && $1 !~ /^tests\// { print $1 }' |
  grep -v '^/' | xargs ninja -C "$dir" || status=1

mapfile -t exes < <(ninja -C "$dir" -t targets all | awk -F': ' '$2 ~ /_EXECUTABLE_LINKER/ && $1 ~ /^tests\/tests_/ { print $1 }' | sort)
mapfile -t all_tests < <(ctest --preset "$preset" -N | sed -n 's/^ *Test *#[0-9]*: *//p')
# Each test's executable: a module's tests share one, tests_<group> (tools/test-targets.sh).
declare -A exe_of=() is_exe=()
for e in "${exes[@]}"; do is_exe["${e#tests/}"]=1; done
while read -r name target; do exe_of["$name"]="$target"; done <"$dir/test-groups.txt"

echo "test-batches: ${#exes[@]} test executables in batches of $size, then the rest"
for ((i = 0; i < ${#exes[@]}; i += size)); do
  batch=("${exes[@]:i:size}")
  echo "::group::test-batches: build $((i + 1))-$((i + ${#batch[@]})) of ${#exes[@]}"
  ninja -C "$dir" -k 0 "${batch[@]}" || status=1
  echo "::endgroup::"
  names=()
  declare -A in_batch=()
  for e in "${batch[@]}"; do in_batch["${e#tests/}"]=1; done
  for t in "${all_tests[@]}"; do
    [[ -n "${in_batch[${exe_of[$t]:-}]:-}" ]] && names+=("$t")
  done
  unset in_batch
  if ((${#names[@]})); then
    regex="^($(IFS='|'; echo "${names[*]}"))\$"
    "$@" ctest --preset "$preset" -R "$regex" || status=1
  fi
  rm -f "${batch[@]/#/$dir/}" "${batch[@]/#/$dir/}.exe"
done

rest=()
skip="${TEST_BATCHES_SKIP:-}"
for t in "${all_tests[@]}"; do
  [[ -n "${is_exe[${exe_of[$t]:-}]:-}" ]] && continue
  if [[ -n "$skip" && "$t" =~ $skip ]]; then continue; fi
  rest+=("$t")
done
if [[ -n "$skip" ]]; then echo "test-batches: leaving out the leftover tests matching $skip (another job runs them)"; fi
if ((${#rest[@]} > 0)); then
  echo "test-batches: the ${#rest[@]} tests no batch named"
  regex="^($(IFS='|'; echo "${rest[*]}"))\$"
  "$@" ctest --preset "$preset" -R "$regex" || status=1
fi
exit $status
