#!/usr/bin/env bash
# The merge queue's Linux release compile, spread over several runners (.github/workflows/ci.yml,
# `linux-compile` and `linux-gcc`; cache.yml, which refreshes the cache those read). Nearly all of
# that build is compiling, so each `shard` runner compiles one share of the objects and hands over
# the compiler cache entries it made; `all` then runs the whole build on top of them, every compile
# a hit, and links.
#
#   tools/queue-build.sh take <artifact>          unpack the cache entries the newest queue runs
#                                                 handed over under this name
#   tools/queue-build.sh unpack <dir>             unpack every .tar of entries in dir
#   tools/queue-build.sh shard <k> <n> <out-dir>  compile share k (0 .. n-1) of what the change
#                                                 needs; its cache entries go to out-dir
#   tools/queue-build.sh hand <out-dir>           after any other build: its entries go to out-dir
#   tools/queue-build.sh used <k> <n> <out-dir>   compile share k of the WHOLE tree; every cache entry
#                                                 it read or made goes to out-dir
#   tools/queue-build.sh all                      build what the change needs, link included
#
# A QUEUED CHANGE COMPILES ONLY WHAT NO QUEUE RUN HAS COMPILED YET. Each group is built on top of
# those ahead of it, and main's cache (cache.yml) is saved some minutes after a merge, so without
# `take` every group compiled the changes ahead of it again. What `shard` and `hand` hand over is
# all their tree needed beyond the cache main had saved, whether made here or taken from another run,
# so the newest few runs' entries are enough. An entry is found by what it was compiled from:
# one that does not fit is never read, and one that is missing is compiled.
#
# BASE is the ref the change is measured from (tools/change-scope.mjs): a NARROW change builds its own
# files, every file that includes one and the programs and tests those are in; a WIDE one builds
# everything. BUILD is the configured release directory (build/release).
#
# ge:summary The merge queue's release compile, whole or one runner's share of its objects
# ge:keywords merge-queue shard cache-entries reuse compile ccache linux-gcc ci narrow wide
# ge:skill build
set -euo pipefail
cd "$(dirname "$0")/.."
build="${BUILD:-build/release}"
base="${BASE:-origin/main}"

usage() {
  sed -n '2,20s/^# \{0,1\}//p' "$0" >&2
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

# The entries there are before a build, which are not worth handing over, in a file whose own time
# tells the ones the build reads or makes (ccache sets an entry's time when it reads it). `take`
# notes them before it adds other runs' entries, so those are handed on when this tree reads them.
base_list="${CCACHE_DIR:-}.base"
note_base() {
  : "${CCACHE_DIR:?queue-build: set CCACHE_DIR to the compiler cache the entries are in}"
  mkdir -p "$CCACHE_DIR"
  entries >"$base_list"
}
age() { find "$CCACHE_DIR" -type f -exec touch -d '1 hour ago' {} +; }

unpack() {
  local t
  mkdir -p "$CCACHE_DIR"
  find "$1" -name '*.tar' | while read -r t; do
    tar -xf "$t" -C "$CCACHE_DIR" || echo "queue-build: $t is damaged; its files are compiled instead"
    rm "$t"
  done
}

# The newest four runs that handed over this artifact, finished or not. A pull request's run may
# name an artifact as it likes, a fork's too, so only the merge queue's branches and main of this very
# repository are read: nothing unmerged and unqueued reaches another change's build. Few, because the workflow's token may ask GitHub a thousand times an hour, every job of every run counted.
take() {
  local name="$1" dir ids id
  note_base
  dir="$(mktemp -d)"
  ids="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=$name&per_page=50" \
    --jq '[.artifacts[] | select((.expired | not) and .workflow_run.repository_id == .workflow_run.head_repository_id
      and (.workflow_run.head_branch | . == "main" or startswith("gh-readonly-queue/"))) | .id][:4][]' || true)"
  for id in $ids; do
    (gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" >"$dir/$id.zip" &&
      unzip -q "$dir/$id.zip" -d "$dir/$id" || echo "queue-build: artifact $id did not come; going on without it") &
  done
  wait
  unpack "$dir"
  rm -rf "$dir"
  age
  echo "queue-build: $name of $(wc -w <<<"$ids") runs adds $(LC_ALL=C comm -13 "$base_list" <(entries) | wc -l) cache entries"
}

# Packs the entries read or made since the base was noted: all of them for `used`, else those the
# base lacks.
hand() {
  local tar="$1" which="$2" list
  list="$(mktemp)"
  entries -newer "$base_list" >"$list"
  if [[ "$which" != used ]]; then
    LC_ALL=C comm -13 "$base_list" "$list" >"$list.new"
    mv "$list.new" "$list"
  fi
  mkdir -p "$(dirname "$tar")"
  tar -cf "$tar" -C "$CCACHE_DIR" -T "$list"
  echo "queue-build: hands over $(wc -l <"$list") cache entries, $(du -h "$tar" | cut -f1)"
  rm -f "$list"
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
# `new` hands over the entries this tree needed and main's cache lacked. `used` hands over every
# entry it read or made, so all the shares together are exactly one tree's cache.
shard() {
  local k="$1" n="$2" out="$3" which="$4" want objects generated
  : "${CCACHE_DIR:?queue-build: set CCACHE_DIR to the compiler cache the share is read out of}"
  mkdir -p "$out" "$CCACHE_DIR"
  if [[ "$which" == used ]]; then want=all; else want="$(targets)"; fi
  [[ -n "$want" ]] || return 0
  # Every object the targets are made of, shared out by a hash of its name: a directory of slow
  # files is split evenly, and a file is the same share's in every run, so a share takes over only its
  # own artifact of the runs before it.
  objects="$(xargs ninja -C "$build" -t commands <<<"$want" |
    sed -nE 's/.* -o ([^ ]+\.o) -c .*/\1/p' | LC_ALL=C sort -u |
    LC_ALL=C awk -v k="$k" -v n="$n" 'BEGIN { for (i = 1; i < 128; i++) ord[sprintf("%c", i)] = i }
      { h = 0; for (i = 1; i <= length($0); i++) h = (h * 31 + ord[substr($0, i, 1)]) % 1000003
        if (h % n == k) print }')"
  [[ -n "$objects" ]] || return 0
  echo "queue-build: share $k of $n: $(wc -l <<<"$objects") objects"
  if [[ "$which" == used || ! -f "$base_list" ]]; then
    note_base
    age
  fi
  generated="$(ninja -C "$build" -t targets all | sed -nE 's/^([^/].*\.(hpp|cpp)): CUSTOM_COMMAND$/\1/p')"
  (
    cd "$build"
    xargs -d '\n' dirname <<<"$objects"$'\n'"$generated" | sort -u | xargs -d '\n' mkdir -p
    xargs -d '\n' ninja -t commands -s <<<"$generated" | sort -u | run_all >/dev/null 2>&1
    xargs -d '\n' ninja -t commands -s <<<"$objects" | run_all
  )
  hand "$out/share-$k.tar" "$which"
}

case "${1:-}" in
  shard | used)
    [[ $# == 4 && "$2" =~ ^[0-9]+$ && "$3" =~ ^[1-9][0-9]*$ ]] || usage
    if [[ "$1" == used ]]; then shard "$2" "$3" "$4" used; else shard "$2" "$3" "$4" new; fi
    ;;
  take | unpack)
    [[ $# == 2 ]] || usage
    "$1" "$2"
    ;;
  hand)
    [[ $# == 2 && -f "$base_list" ]] || usage
    hand "$2/entries.tar" new
    ;;
  all)
    want="$(targets)"
    if [[ -n "$want" ]]; then xargs ninja -C "$build" <<<"$want"; fi
    ;;
  *) usage ;;
esac
