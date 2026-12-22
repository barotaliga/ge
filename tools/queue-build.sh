#!/usr/bin/env bash
# The merge queue's Linux release compile, spread over several runners (.github/workflows/ci.yml,
# `linux-compile` and `linux-gcc`; cache.yml, which refreshes the cache those read). Nearly all of
# that build is compiling, so each `shard` runner compiles one share of the objects and hands over
# the compiler cache entries it made; `all` then runs the whole build on top of them, every compile
# a hit, and links.
#
#   tools/queue-build.sh shard <k> <n> <out-dir>  compile share k (0 .. n-1) of what the change
#                                                 needs; the new cache entries go to out-dir
#   tools/queue-build.sh used <k> <n> <out-dir>   compile share k of the WHOLE tree; every cache entry
#                                                 it read or made goes to out-dir
#   tools/queue-build.sh all                      build what the change needs, link included
#
# BASE is the ref the change is measured from (tools/change-scope.mjs): a NARROW change builds its own
# files, every file that includes one and the programs and tests those are in; a WIDE one builds
# everything. BUILD is the configured release directory (build/release).
#
# ge:summary The merge queue's release compile, whole or one runner's share of its objects
# ge:keywords merge-queue shard compile ccache linux-gcc ci narrow wide
# ge:skill build
set -euo pipefail
cd "$(dirname "$0")/.."
build="${BUILD:-build/release}"
base="${BASE:-origin/main}"

usage() {
  sed -n '2,17s/^# \{0,1\}//p' "$0" >&2
  exit 2
}

# The targets the change needs, one a line: `all` when it is wide, none when it reaches no target.
targets() {
  local scope
  scope="$(node tools/change-scope.mjs --base="$base")"
  echo "queue-build: the change is $scope" >&2
  if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then echo "$scope" >>"$GITHUB_STEP_SUMMARY"; fi
  if [[ "$scope" == narrow* ]]; then
    node tools/change-scope.mjs --base="$base" --targets --build="$build" --link-tests
  else
    echo all
  fi
}

# The compiler cache's entries (its statistics and locks are left out); find's own tests narrow them.
entries() {
  (cd "$CCACHE_DIR" && find . -type f -path './?/*' ! -name stats ! -name CACHEDIR.TAG ! -name '*.lock' "$@" | LC_ALL=C sort)
}

# Runs the shell commands on stdin, one a line, side by side; names each that failed.
run_all() {
  xargs -d '\n' -n 1 -P "$(nproc)" sh -c 'sh -c "$1" || echo "queue-build: failed: ${1##* -c }"' sh
}

# A SHARE WARMS THE CACHE AND JUDGES NOTHING: a file that does not compile here is compiled again,
# with its error, by `all`. Ninja is asked for the commands and not for the objects, because its
# graph makes an object wait for every library its program links (2,500 files for one lab's), which
# the compiler does not need: only the generated sources, and scripts alone write those.
#
# `new` hands over the entries the share made. `used` hands over the ones it read as well (ccache
# sets an entry's time when it reads it), so all the shares together are exactly one tree's cache.
shard() {
  local k="$1" n="$2" out="$3" hand="$4" want objects generated before
  : "${CCACHE_DIR:?queue-build: set CCACHE_DIR to the compiler cache the share is read out of}"
  mkdir -p "$out" "$CCACHE_DIR"
  if [[ "$hand" == used ]]; then want=all; else want="$(targets)"; fi
  [[ -n "$want" ]] || return 0
  # Every object the targets are made of, in the same order on every runner. Every nth one is this
  # share, so a directory of slow files is split evenly.
  objects="$(xargs ninja -C "$build" -t commands <<<"$want" |
    sed -nE 's/.* -o ([^ ]+\.o) -c .*/\1/p' | LC_ALL=C sort -u |
    awk -v k="$k" -v n="$n" 'NR % n == k')"
  [[ -n "$objects" ]] || return 0
  echo "queue-build: share $k of $n: $(wc -l <<<"$objects") objects"
  before="$(mktemp)"
  entries >"$before"
  if [[ "$hand" == used ]]; then find "$CCACHE_DIR" -type f -exec touch -d '1 hour ago' {} +; fi
  generated="$(ninja -C "$build" -t targets all | sed -nE 's/^([^/].*\.(hpp|cpp)): CUSTOM_COMMAND$/\1/p')"
  (
    cd "$build"
    xargs -d '\n' dirname <<<"$objects"$'\n'"$generated" | sort -u | xargs -d '\n' mkdir -p
    xargs -d '\n' ninja -t commands -s <<<"$generated" | sort -u | run_all >/dev/null 2>&1
    xargs -d '\n' ninja -t commands -s <<<"$objects" | run_all
  )
  if [[ "$hand" == used ]]; then
    entries -newer "$before" >"$before.new"
  else
    LC_ALL=C comm -13 "$before" <(entries) >"$before.new"
  fi
  tar -cf "$out/share-$k.tar" -C "$CCACHE_DIR" -T "$before.new"
  echo "queue-build: $(wc -l <"$before.new") $hand cache entries, $(du -h "$out/share-$k.tar" | cut -f1)"
  rm -f "$before" "$before.new"
}

case "${1:-}" in
  shard | used)
    [[ $# == 4 && "$2" =~ ^[0-9]+$ && "$3" =~ ^[1-9][0-9]*$ ]] || usage
    if [[ "$1" == used ]]; then shard "$2" "$3" "$4" used; else shard "$2" "$3" "$4" new; fi
    ;;
  all)
    want="$(targets)"
    if [[ -n "$want" ]]; then xargs ninja -C "$build" <<<"$want"; fi
    ;;
  *) usage ;;
esac
