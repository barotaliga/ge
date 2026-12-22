#!/usr/bin/env bash
# clang-tidy's bug-finding checks (.clang-tidy) over the tree's .cpp files, in parallel
# (`make lint`, CI's `lint` job). Needs a built tree: the compile database and Ninja's header
# dependencies come from it.
#
#   tools/lint.sh BUILD_DIR            every .cpp (CI on main)
#   tools/lint.sh BUILD_DIR BASE_REF   only what a change since BASE_REF can move (CI on a PR):
#                                      each changed .cpp, and each .cpp whose object includes a
#                                      changed header (HeaderFilterRegex reports a header's
#                                      findings through the files that include it)
#   LINT_SAMPLE=1 tools/lint.sh ...    the same, but a changed header through one includer: its
#                                      own findings, without every file that includes it
#                                      (`make precheck` sets it; LINT_SAMPLE=0 there lints them
#                                      all, and main's full lint checks every includer)
#
# A change to the lint's own rules (.clang-tidy, this script) lints everything, since any file's
# findings can move. A change to the build's CMake does not: it most often adds a source, which
# the change lists anyway, and a full lint on a pull request takes longer than main takes to
# move on. Every push to main still lints every file, which catches what a flag change moves.
# JOBS=N sets the parallelism (default: cores).
#
# ge:summary Runs clang-tidy in parallel over every .cpp, or what a change reaches (make lint)
# ge:keywords ci lint clang-tidy changed-files parallel header-dependencies
# ge:skill build
set -euo pipefail
cd "$(dirname "$0")/.."

build="${1:?usage: tools/lint.sh BUILD_DIR [BASE_REF]}"
base="${2:-}"
jobs="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
[[ -f "$build/compile_commands.json" ]] ||
  { echo "lint: $build/compile_commands.json missing; run \`make build\` first." >&2; exit 2; }

mapfile -t all < <(git ls-files --cached --others --exclude-standard '*.cpp')
files=("${all[@]}")

if [[ -n "$base" ]]; then
  if ! merge_base="$(git merge-base "$base" HEAD 2>/dev/null)"; then
    echo "lint: no merge base with $base (a shallow clone? fetch with depth 0); linting all." >&2
  else
    mapfile -t changed < <(git diff --name-only --diff-filter=d "$merge_base" -- ; git ls-files --others --exclude-standard)
    full=0
    for f in "${changed[@]}"; do
      case "$f" in
        .clang-tidy | tools/lint.sh) full=1 ;;
      esac
    done
    if (( ! full )); then
      root="$PWD"
      buildabs="$(cd "$build" && pwd)"
      # Ninja's deps: "<dir>/CMakeFiles/<target>.dir/<object>: #deps ..." then one indented path
      # per line, absolute or relative to the build directory (a build inside the tree writes
      # "../../engine/x.hpp"). The object's source is its first .cpp in the tree (GCC lists it
      # first; Apple Clang puts toolchain headers before it). Print every source whose object
      # reads a changed file; with LINT_SAMPLE=1, a changed header is linted through its first
      # includer alone, which reports the header's own findings (each changed .cpp is still linted). The list goes through
      # the environment: macOS's awk refuses a newline in a -v value.
      affected="$(ninja -C "$build" -t deps | LINT_CHANGED="$(printf '%s\n' "${changed[@]}")" awk -v root="$root" -v build="$buildabs" -v sample="${LINT_SAMPLE:-0}" '
        function norm(p) {
          if (substr(p, 1, 1) != "/") p = build "/" p
          while (sub(/\/\.\//, "/", p)) {}
          while (sub(/\/[^\/]+\/\.\.\//, "/", p)) {}
          return p
        }
        function flush(   h) {
          if (src != "") {
            if (direct || (src in want)) hit[src] = 1
            for (h in heads) {
              if (!sample || !(h in seen)) { seen[h] = 1; hit[src] = 1 }
            }
          }
          src = ""; direct = 0; split("", heads)
        }
        BEGIN { n = split(ENVIRON["LINT_CHANGED"], c, "\n"); for (i = 1; i <= n; i++) if (c[i] != "") want[root "/" c[i]] = 1 }
        /^[^ ]/ { flush(); next }
        /^    / {
          p = norm(substr($0, 5))
          if (src == "" && p ~ /\.cpp$/ && index(p, root "/") == 1) src = p
          if (p in want) { if (p ~ /\.(hpp|h)$/) heads[p] = 1; else direct = 1 }
        }
        END { flush(); for (s in hit) print substr(s, length(root) + 2) }')"
      files=()
      for f in "${all[@]}"; do
        if grep -qxF -- "$f" <<<"$affected" || printf '%s\n' "${changed[@]}" | grep -qxF -- "$f"; then
          files+=("$f")
        fi
      done
      echo "lint: ${#files[@]} of ${#all[@]} files reach a change since $base."
    else
      echo "lint: the lint's own rules changed since $base; linting all ${#all[@]} files."
    fi
  fi
fi

# A file this build does not compile (the GPU's or the window's, in a build without them) has
# no flags to lint it with: it is left to CI, whose lint build has every feature on.
db="$build/compile_commands.json"
kept=()
for f in "${files[@]}"; do
  if grep -qF -- "$PWD/$f\"" "$db"; then kept+=("$f"); fi
done
if (( ${#kept[@]} < ${#files[@]} )); then
  echo "lint: $(( ${#files[@]} - ${#kept[@]} )) files are not in this build ($build); CI lints them."
fi
files=("${kept[@]}")

(( ${#files[@]} )) || { echo "lint: nothing to lint."; exit 0; }

# The compile database is the build's compiler's: GCC's names warnings clang-tidy's Clang has never
# heard of (a sanitizer build's -Wno-maybe-uninitialized), and an unknown option is no finding.
extra=(--extra-arg=-Wno-unknown-warning-option)

# On macOS the compile database is Apple Clang's, which names no SDK and reads the SDK's own libc++,
# newer than clang-tidy 18 can parse: give clang-tidy the SDK for the C headers and its own
# install's libc++ (llvm@18's, tools/setup-macos.sh) for the C++ ones.
if [[ "$(uname -s)" == Darwin ]]; then
  libcxx="$(dirname "$(realpath "$(command -v clang-tidy)")")/../include/c++/v1"
  [[ -d "$libcxx" ]] ||
    { echo "lint: no libc++ headers beside clang-tidy ($libcxx); run tools/setup-macos.sh for llvm@18's." >&2; exit 2; }
  extra+=(--extra-arg=-isysroot "--extra-arg=$(xcrun --show-sdk-path)" --extra-arg=-nostdinc++
    --extra-arg=-isystem "--extra-arg=$libcxx")
fi

echo "lint: clang-tidy over ${#files[@]} files, $jobs at a time."
# xargs exits non-zero when any clang-tidy did. Its progress and "N warnings generated" lines
# (the suppressed ones, from system headers) are dropped, so only findings are printed.
set +e
printf '%s\n' "${files[@]}" | xargs -P "$jobs" -n 4 clang-tidy -p "$build" --quiet "${extra[@]}" 2>&1 |
  grep -vE '^[0-9]+ warnings? (and [0-9]+ errors? )?generated\.$|^\[[0-9]+/[0-9]+\] Processing file |^Suppressed [0-9]+ warnings|^Use -header-filter|^\.?$'
status=${PIPESTATUS[1]}
set -e
if (( status != 0 )); then
  echo "lint: clang-tidy found the problems above. Fix each at its file and line (.clang-tidy says why the check is on)." >&2
  exit 1
fi
echo "lint: ${#files[@]} files clean."
