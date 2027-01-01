#!/usr/bin/env bash
# CI's cheap gates on this tree, before the push (`make precheck`): the checks that cost the most
# CI rounds, each a minute or less here, those that need no build side by side. A red gate does not stop the ones after
# it, so one round shows everything to fix; only a failed build stops (nothing after it can run).
# Each red gate's whole log is printed, up to 400 lines (every lint finding in every file).
#
#   1. fmt-check     clang-format over every source
#   2. agents-check  the links, the router, the line cap (warns past 1000, fails past 2000; skill: split-big-files), the ge: tags, the lessons
#   3. libm-check    no <cmath> transcendental in simulation code
#      dead-code     REPORT ONLY, after the build: functions defined and never called
#                    (tools/dead-code.mjs, `make dead-code`), the change's own named
#      se-games-check Shooter's Edge's licence for every SE_GAMES subset (tools/check-se-games.cmake)
#   4. release       the changeset fragments valid
#      mapsdk        the map SDK's Python tests (tools/mapsdk), all but the real builds
#      lift-check    a session that read GPL source changed code only of that licence. What it
#                    read is asked FIRST (`tools/licence-guard.mjs sweep`: its transcript, or
#                    its own statement); with neither, precheck stops there
#      gpl-audit     when the change reaches C or C++: the changed MPL-2.0 files against the GPL
#                    sources (about 20 s; whole, `make gpl-audit`, about a minute, when the
#                    audit or its lists change; CI's gpl-audit job runs it whole)
#      gpl-trace     when the change reaches C or C++ in a GPL directory: the changed files against
#                    the sources they were written from (about 20 s; whole, `make gpl-trace`,
#                    about a minute, when the audit or its lists change)
#      gpl-tree      when the change reaches C or C++: the changed files against our own code on
#                    the other side of the licence line (`make gpl-tree`, about 15 s; CI runs it whole)
#   5. build         a NARROW change (tools/change-scope.mjs: C++ in one game module, game,
#                    plugin, engine module or test) builds its own files, every file that includes
#                    one and the programs they are linked into; any other change every object and
#                    every program but the test executables (PRECHECK_WIDE=1: always that;
#                    PRECHECK_FULL_BUILD=1: the whole build); a change no build reads (prose,
#                    the gates' Node and Python tools) stops after step 4; under PRECHECK_MIN_FREE_GB
#                    (default 10) free it warns first, and a full disk is named as the cause
#   6. lint          clang-tidy over what the change since BASE (default origin/main) reaches,
#                    a changed header through one includer (LINT_SAMPLE=0: every includer)
#      clang-syntax  Clang's front end (-fsyntax-only, the tree's warnings, -Werror) over what
#                    the change reaches: warnings GCC lacks and the macOS build has
#                    (tools/clang-syntax.mjs; build/clang is configured for it, never built)
#      narrowing     the number conversions only MSVC refuses (tools/msvc-narrowing.mjs)
#      shaders       every embedded WGSL shader through Tint (incremental: only what changed)
#      web           the browser build, when the change reaches the GPU, web or build files and
#                    Emscripten is installed (tools/emsdk.sh)
#   7. tests         cli_diagnostics_test (every message held to the diagnostics convention),
#                    each changed test, and the test every changed file's ge:test tag names,
#                    only their executables linked; when the disk cannot hold them all, a
#                    batch at a time, each batch's executables deleted after it runs
#   8. digests       each lab the change reaches (`ge digest --affected --list`) at its smoke flags,
#                    against tests/digests: a digest the change moved is caught here,
#                    not by CI's labs_smoke a round later
#
# It is CI's Linux half: CI runs no Linux build, test or lint on a pull request or in the queue,
# only Windows and macOS (what can come out different) and the gates again, so a push that skips
# this lands untested on Linux. A game repo has `ge precheck` instead (engine/cli/ge/ci.hpp).
#
#   tools/precheck.sh BUILD_DIR PRESET [BASE_REF]
#
# ge:summary CI's cheap gates before a push: format, agents, libm, lint, tests, the reached labs
# ge:keywords ci precheck gates fmt-check agents-check libm-check lint changed-files affected-tests
# ge:keywords reached-labs digests disk-full test-batches batch delete-executables
# ge:skill commit
set -euo pipefail
# Some cloud machines have AVX-512 without its half-float part, and Mesa's software GPU (lavapipe)
# then compiles a picture's shader to an instruction the processor lacks: the labs die of signal 4
# (Illegal instruction) wherever a world is drawn. Held to AVX they draw the same pictures.
if [[ -z "${GALLIUM_OVERRIDE_CPU_CAPS:-}" ]] && grep -qw avx512f /proc/cpuinfo 2>/dev/null &&
  ! grep -qw avx512_fp16 /proc/cpuinfo; then
  export GALLIUM_OVERRIDE_CPU_CAPS=avx
fi
cd "$(dirname "$0")/.."

build="${1:?usage: tools/precheck.sh BUILD_DIR PRESET [BASE_REF]}"
preset="${2:?usage: tools/precheck.sh BUILD_DIR PRESET [BASE_REF]}"
base="${3:-origin/main}"
start=$SECONDS

log="$build/precheck.log"
mkdir -p "$build"
: >"$log"
failed=()

# One gate: its output appended to $log, and shown only when it fails.
gate() {
  local name="$1"
  shift
  local t=$SECONDS one="$build/precheck-gate.log"
  if ! "$@" >"$one" 2>&1; then
    local lines
    lines=$(wc -l <"$one")
    head -n 400 "$one" >&2
    ((lines > 400)) && echo "... $((lines - 400)) more lines in $log" >&2
    echo "precheck: $name failed (above)." >&2
    failed+=("$name")
    cat "$one" >>"$log"
    return 1
  fi
  cat "$one" >>"$log"
  echo "precheck: $name ok ($((SECONDS - t)) s)"
}

# The gates that need no build run SIDE BY SIDE: `spawn` starts one (its output, result and time in
# files of its own), `reap` waits for them all and reports each as `gate` does, in the order started.
spawned=()
spawn() {
  local name="$1" one="$build/precheck-gate-$1"
  shift
  spawned+=("$name")
  rm -f "$one.rc"
  {
    local t=$SECONDS rc=0
    "$@" >"$one.log" 2>&1 || rc=$?
    echo "$rc $((SECONDS - t))" >"$one.rc"
  } &
}
replay() { cat "$1.log" && return "$2"; }
reap() {
  wait
  local name rc took
  for name in ${spawned[@]+"${spawned[@]}"}; do
    rc=1 took=0
    read -r rc took <"$build/precheck-gate-$name.rc" || true
    if ((rc == 0)); then
      cat "$build/precheck-gate-$name.log" >>"$log"
      echo "precheck: $name ok ($took s)"
    else
      gate "$name" replay "$build/precheck-gate-$name" "$rc" || true
    fi
    rm -f "$build/precheck-gate-$name.log" "$build/precheck-gate-$name.rc"
  done
  spawned=()
}

# What this session read of GPL source, before anything else: from its transcript, or by its own
# statement where there is none to read (a project thread). Neither is a stop, never a pass.
if ! guard_said="$(node tools/licence-guard.mjs sweep 2>&1)"; then
  printf '%s\n' "$guard_said" | tee -a "$log" >&2
  echo "precheck: stopped before any gate ran: state what this session has read (above)." >&2
  exit 1
fi
printf '%s\n' "$guard_said" | tee -a "$log"

spawn fmt-check make -s fmt-check
spawn agents-check make -s agents-check
spawn libm-check make -s libm-check
spawn se-games-check make -s se-games-check
spawn release python3 tools/release.py check
spawn mapsdk env MAPSDK_BUILD=0 python3 -m unittest discover -s tools/mapsdk -p 'test_*.py'

# A change no build reads (prose as ci.yml's scope job counts it, the workflows, the Makefile, the
# gates' own Node and Python tools, this script, .gitignore) stops at the gates above: building 10 GB to test it proves nothing more.
# A stale local base makes the lint and the reach read main's own newer files as this change's.
if [[ "$base" == origin/* ]] && ! git fetch -q origin "${base#origin/}" 2>/dev/null; then
  echo "precheck: could not fetch $base; the change is measured against the local copy." >&2
fi
merge_base="$(git merge-base "$base" HEAD 2>/dev/null || echo HEAD)"
gate_only='^(docs/|\.agents/|\.changes/|porting/.*\.md$|[^/]*\.md$|LICENSE$|\.gitignore$|\.github/|Makefile$|tools/precheck\.sh$|tools/[^/]*\.(mjs|py)$|tools/mapsdk/)'
# The list is taken whole first: under pipefail, grep -q quitting at its first match would kill
# the listing with SIGPIPE and fail the pipe, and the build would be skipped.
touched="$(git diff --name-only "$merge_base" --; git ls-files --others --exclude-standard)"
# A session that read GPL source writes code only in directories of that licence (lift skill):
# the reads were recorded by the sweep above, and the change is held to them.
spawn lift-check node tools/lift.mjs check --base="$base"
changed_cxx="$({ grep -E '\.(c|h|cc|cpp|hpp|inc|inl)$' <<<"$touched" || true; } | while read -r f; do if [[ -f "$f" ]]; then echo "$f"; fi; done | paste -sd, -)"
# A deleted file goes to the audits too: its entries in their lists are out of date.
audited_cxx="$({ grep -E '\.(c|h|cc|cpp|hpp|inc|inl)$' <<<"$touched" || true; } | paste -sd, -)"
# The GPL audit: the changed MPL-2.0 files against every GPL source, and every MPL-2.0 file when
# the audit itself changes (its tool, its lists, the sources' manifest). The sources are fetched
# once, before the audits that read them start together (under 3 GB each on the whole tree).
if [[ -n "$audited_cxx" ]] || grep -Eq '^tools/(similarity|code-tokens)\.mjs$|^\.agents/skills/lift/' <<<"$touched"; then
  gate gpl-sources node tools/similarity.mjs fetch || true
fi
if grep -Eq '^tools/(similarity|code-tokens)\.mjs$|^\.agents/skills/lift/' <<<"$touched"; then
  spawn gpl-audit make -s gpl-audit
elif [[ -n "$audited_cxx" ]]; then
  spawn gpl-audit node tools/similarity.mjs audit --fetch --ours="$audited_cxx"
fi
# Our GPL-side rewrites against the sources they port: far enough that none traces back.
if grep -Eq '^tools/(similarity|code-tokens)\.mjs$|^\.agents/skills/lift/' <<<"$touched"; then
  spawn gpl-trace make -s gpl-trace
elif [[ -n "$audited_cxx" ]]; then
  gpl_side="$(node tools/similarity.mjs side --ours="$audited_cxx")"
  if [[ -n "$gpl_side" ]]; then
    spawn gpl-trace node tools/similarity.mjs audit --fetch --side=gpl --ours="$gpl_side"
  fi
fi
if grep -Eq '^tools/(similarity|code-tokens)\.mjs$' <<<"$touched"; then
  spawn gpl-tree make -s gpl-tree # the tool itself changed: the whole tree, as CI runs it
elif [[ -n "$audited_cxx" ]]; then
  spawn gpl-tree node tools/similarity.mjs tree --ours="$audited_cxx"
fi
reap
if ! grep -Evq "$gate_only" <<<"$touched"; then
  if ((${#failed[@]})); then
    echo "precheck: red: ${failed[*]} (each above; every gate's output in $log). Fix them, then" \
      "make precheck again." >&2
    exit 1
  fi
  echo "precheck: the change touches nothing a build reads, so the gates are all of it" \
    "($((SECONDS - start)) s); push."
  echo "precheck: GPL source read, for the pull request: ${guard_said##*licence-guard sweep: }"
  exit 0
fi

# The debug build's ASan test executables alone reach about 34 GB, so a small cloud disk fills
# mid-build. Say so before the build starts, with the safe cleanup (link outputs only: the
# objects stay, and only the executables a later build needs are linked again).
free_gb=$(df -Pk "$build" 2>/dev/null | awk 'NR==2 {print int($4 / 1048576)}')
cleanup="find $build/tests -maxdepth 1 -type f -name 'tests_*' -delete"
if [[ -n "$free_gb" ]] && ((free_gb < ${PRECHECK_MIN_FREE_GB:-10})); then
  echo "precheck: only $free_gb GB free under $build; the build can fill the disk. Free space" \
    "first: $cleanup (the test executables, linked again as needed)." >&2
fi
# Every object compiles (a compile error anywhere is caught, and the include graph the reach and
# the lint read is whole), and every library and program links, but no test executable: those
# are about 34 GB under ASan, so only the ones the change reaches are linked, below.
# PRECHECK_FULL_BUILD=1 builds everything, as `make build` does.
lean_build() {
  tools/ccache-share.sh restore || true
  tools/configure.sh "$preset" >/dev/null
  local targets
  # A NARROW change (tools/change-scope.mjs: C++ in a game module, a game, a plugin, an engine
  # module or a test, and nothing the build itself reads) builds only its own files, every file
  # that includes one, the libraries and programs those are in and the programs that link them:
  # a change to one game module compiles no other game's tests, and what main changed elsewhere
  # since the last build is not rebuilt for it. PRECHECK_WIDE=1 builds every object as below.
  if [[ "$build_scope" == narrow* ]]; then
    mapfile -t targets < <(node tools/change-scope.mjs --base="$base" --targets --build="$build" \
      --also=ge,labs)
  else
    mapfile -t targets < <(ninja -C "$build" -t targets all 2>/dev/null | awk -F': ' '
      $2 ~ /^(C|CXX)_COMPILER|_LIBRARY_LINKER/ { print $1 }
      $2 ~ /_EXECUTABLE_LINKER/ && $1 !~ /^tests\// { print $1 }' | grep -v '^/')
  fi
  ((${#targets[@]})) || return 1
  printf '%s\n' "${targets[@]}" | xargs ninja -C "$build"
}
build_scope="wide: PRECHECK_WIDE=1"
[[ "${PRECHECK_WIDE:-0}" == 1 ]] || build_scope="$(node tools/change-scope.mjs --base="$base")"
if [[ "${PRECHECK_FULL_BUILD:-0}" == 1 ]]; then
  build_scope="wide: PRECHECK_FULL_BUILD=1"
fi
echo "precheck: the build is $build_scope"
if [[ "${PRECHECK_FULL_BUILD:-0}" == 1 ]]; then
  build_step=(make -s build PRESET="$preset")
else
  build_step=(lean_build)
fi
if ! gate build "${build_step[@]}"; then
  if grep -qE 'No space left on device|Bus error' "$log" 2>/dev/null; then
    echo "precheck: the disk filled during the build. Free space ($cleanup, or remove other" \
      "build trees), then make precheck again." >&2
  fi
  echo "precheck: the build failed, so the lint, the tests and the digests could not run;" \
    "red: ${failed[*]}. Fix them, then make precheck again." >&2
  exit 1
fi
# A good build's objects kept for the next cloud container (in the background; a no-op elsewhere).
tools/ccache-share.sh save || true
gate lint env LINT_SAMPLE="${LINT_SAMPLE:-1}" tools/lint.sh "$build" "$base" || true
gate clang-syntax node tools/clang-syntax.mjs build/clang --configure --headers-from="$build" --base="$base" || true
gate narrowing node tools/msvc-narrowing.mjs build/clang --headers-from="$build" --base="$base" || true
# shaders_check exists only where the build has the GPU and Tint (GE_GPU, GE_TINT).
if grep -q 'shaders_check' "$build/build.ninja" 2>/dev/null; then
  gate shaders cmake --build "$build" --target shaders_check || true
fi
# The browser build (the hub's viewer and player) when the change reaches what it compiles
# differently: the GPU device, the web layer, a game's web folder, the build. Only where
# Emscripten is installed (tools/emsdk.sh where); CI's `web` row builds it in the queue anyway.
web_reach='^(engine/(gpu|web|render)/|games/[a-z_]+/web/|cmake/|CMakeLists\.txt|CMakePresets\.json)'
if emsdk_dir="$(tools/emsdk.sh where 2>/dev/null)" &&
  git diff --name-only "$merge_base" -- | grep -qE "$web_reach"; then
  gate web bash -c ". '$emsdk_dir/emsdk_env.sh' >/dev/null 2>&1 &&
    { [ -f build/web/build.ninja ] || cmake --preset web >/dev/null; } && cmake --build build/web" || true
fi

# The tests the change reaches: changed tests, the ge:test of every changed file, and every test
# whose target the change reaches through the include graph (`ge test --affected --list`: a plugin
# change reaches the game's tests through the game library including its headers). The labs'
# smoke slices are left to the digests below.
mapfile -t changed < <(git diff --name-only --diff-filter=d "$merge_base" --; git ls-files --others --exclude-standard)
tests=(cli_diagnostics_test)
for f in "${changed[@]}"; do
  [[ -f "$f" ]] || continue
  if [[ "$f" == tests/*_test.cpp ]]; then tests+=("$(basename "$f" .cpp)"); fi
  while read -r t; do
    [[ "$t" == tests/*_test.cpp ]] && tests+=("$(basename "$t" .cpp)")
  done < <(sed -n 's/^.*ge:test \(tests\/[^ ]*_test\.cpp\).*$/\1/p' "$f" 2>/dev/null | head -5)
done
while read -r t; do
  [[ "$t" =~ ^[a-z0-9_]+_test$ ]] && tests+=("$t")
done < <("$build/ge" test --affected --list --preset="$preset" --base="$base" 2>/dev/null || true)
mapfile -t tests < <(printf '%s\n' "${tests[@]}" | sort -u)
regex="^($(IFS='|'; echo "${tests[*]}"))\$"
# Only the executables holding the reached tests are linked (lean_build linked none of them): a
# module's tests share one, tests_<group> (tools/test-targets.sh reads the map).
mapfile -t test_targets < <(ninja -C "$build" -t targets all 2>/dev/null |
  sed -n 's/^\(tests\/tests_[a-z0-9_]*\): .*EXECUTABLE_LINKER.*/\1/p' |
  grep -xF -f <(tools/test-targets.sh "$build" "${tests[@]}" | sed 's|^|tests/|') || true)
# A change to a low library (engine/core) reaches every test, and their ASan executables (about
# 200 MB each; 169 of them were 34 GB) outgrow a small
# cloud disk. When the free space cannot hold them all with half to
# spare, they are linked, run and deleted a batch at a time (PRECHECK_TEST_BATCH sets the size;
# the objects stay, so a later build links only what it needs again).
batch=${PRECHECK_TEST_BATCH:-}
if [[ -z "$batch" && -n "$free_gb" ]]; then
  free_now=$(df -Pk "$build" 2>/dev/null | awk 'NR==2 {print int($4 / 1048576)}')
  batch=$(( ${free_now:-$free_gb} * 2 ))  # 200 MB each, half the space to spare
  ((batch < 8)) && batch=8
fi
jobs="$(nproc 2>/dev/null || sysctl -n hw.ncpu)"
if [[ -z "$batch" ]] || ((${#test_targets[@]} <= batch)); then
  if ((${#test_targets[@]})); then
    gate "link tests" ninja -C "$build" "${test_targets[@]}" || true
  fi
  gate "tests (${#tests[@]})" ctest --test-dir "$build" -R "$regex" -j "$jobs" \
    --output-on-failure || true
else
  # One batch: its executables linked, its tests run, the executables deleted again.
  test_batch() {
    local rc=0 names=() t
    ninja -C "$build" "$@" || rc=1
    # The reached tests these executables hold.
    for t in "${tests[@]}"; do
      if printf '%s\n' "$@" | grep -qxF "tests/$(tools/test-targets.sh "$build" "$t")"; then
        names+=("$t")
      fi
    done
    if ((${#names[@]})); then
      ctest --test-dir "$build" -R "^($(IFS='|'; echo "${names[*]}"))\$" -j "$jobs" \
        --output-on-failure || rc=1
    fi
    for t in "$@"; do rm -f "${build:?}/$t"; done
    return $rc
  }
  echo "precheck: ${#test_targets[@]} test executables will not fit the disk at once; linked," \
    "run and deleted $batch at a time (PRECHECK_TEST_BATCH)."
  for ((i = 0; i < ${#test_targets[@]}; i += batch)); do
    part=("${test_targets[@]:i:batch}")
    gate "tests $((i + 1))-$((i + ${#part[@]})) of ${#test_targets[@]}" test_batch "${part[@]}" || true
  done
  # Tests the change reaches that none of those executables holds (none today) run last.
  mapfile -t rest < <(for t in "${tests[@]}"; do
    printf '%s\n' "${test_targets[@]}" | grep -qxF "tests/$(tools/test-targets.sh "$build" "$t")" ||
      echo "$t"
  done)
  if ((${#rest[@]})); then
    gate "tests (${#rest[@]} more)" ctest --test-dir "$build" \
      -R "^($(IFS='|'; echo "${rest[*]}"))\$" -j "$jobs" --output-on-failure || true
  fi
fi

# The labs the change reaches, each against its committed digest, side by side. As in CTest's
# labs_smoke (tests/CMakeLists.txt), the leak check is off: the software GPU driver's worker
# threads keep allocations past exit, which LeakSanitizer would report as the lab's.
# A lab under ASan takes 1.3 to 3 GB (a few that draw a whole map or liquid, 4 to 5), so the side
# by side runs are as many as the memory holds at 3 each, at most one a core, at least one.
labs_digests() {
  local cores mem_gb lab_jobs
  cores=$(nproc 2>/dev/null || sysctl -n hw.ncpu)
  mem_gb=$(awk '/MemAvailable/ {print int($2 / 1048576)}' /proc/meminfo 2>/dev/null || echo 0)
  lab_jobs=$((mem_gb / 3))
  ((mem_gb == 0 || lab_jobs > cores)) && lab_jobs=$cores
  ((lab_jobs < 1)) && lab_jobs=1
  printf '%s\n' "$@" | ASAN_OPTIONS="${ASAN_OPTIONS:+$ASAN_OPTIONS:}detect_leaks=0" \
    xargs -P "$lab_jobs" -I{} \
    "$build/labs" {} --smoke --quiet --check-digests=tests/digests
}
# REPORT ONLY (M97f): functions the build defines and nothing calls (tools/dead-code.mjs), the
# ones in this change's files named, the rest counted. Never a red gate.
if dead="$(node tools/dead-code.mjs "$build" 2>/dev/null)"; then
  mine="$(grep -F -f <(tr ',' '\n' <<<"$changed_cxx" | grep -v '^$' | sed 's/$/:/') <<<"$dead" || true)"
  [[ -n "$mine" ]] && echo "precheck: dead code in this change's files (delete it, or give it a caller):" &&
    echo "$mine"
  echo "precheck: $(tail -n 1 <<<"$dead")"
fi
# A listing that fails (the labs program does not start) is red, never "no lab reached".
reached="$(mktemp)"
list_labs() {
  "$build/ge" digest --affected --list --preset="$preset" --base="$base" 2>&1 | tee "$reached"
}
gate "the labs the change reaches" list_labs || true
mapfile -t labs < <(grep -E '^[a-z0-9-]+$' "$reached" || true)
rm -f "$reached"
if ((${#labs[@]})); then
  gate "digests (${labs[*]})" labs_digests "${labs[@]}" ||
    echo "precheck: a move you meant (a deliberate change of behaviour): $build/ge digest" \
      "--affected --write --preset=$preset --base=$base rewrites every reached lab's digest" \
      "in one step; say why in the PR." >&2
fi
if ((${#failed[@]})); then
  echo "precheck: red: ${failed[*]} (each above; every gate's output in $log). Fix them, then" \
    "make precheck again." >&2
  exit 1
fi
echo "precheck: CI's cheap gates pass ($((SECONDS - start)) s); push, and CI runs the rest."
echo "precheck: GPL source read, for the pull request: ${guard_said##*licence-guard sweep: }"
