#!/usr/bin/env bash
# Emscripten for the web build (the `web` preset: a game's viewer and player for the hub's pages,
# docs/hub.md § Watching in a browser), installed once into .cache/deps/emsdk beside the other
# downloaded dependencies, at the version the tree is built with.
#
#   tools/emsdk.sh          install it when it is missing (a git clone of the SDK's manager, then
#                           its `install` and `activate` of EMSDK_VERSION: about 1 GB, a few
#                           minutes); prints the folder. Nothing to do when it is there.
#   tools/emsdk.sh where    the folder, or nothing (exit 1) when it is not installed
#
# EMSDK set in the environment to an installed SDK wins: nothing is downloaded. `make build:web`
# runs this first, then `source <folder>/emsdk_env.sh` and the web preset's build.
#
# ge:summary Installs Emscripten once into .cache/deps/emsdk for the web viewer's build
# ge:keywords emsdk emscripten web-build web-viewer wasm install toolchain build-web hub
# ge:skill build
set -euo pipefail

EMSDK_VERSION="${EMSDK_VERSION:-7.0.1}"
root="$(cd "$(dirname "$0")/.." && pwd)"
dir="${EMSDK:-$root/.cache/deps/emsdk}"

installed() { [ -f "$dir/emsdk_env.sh" ] && [ -x "$dir/upstream/emscripten/emcc" ]; }

if [ "${1:-}" = where ]; then
  installed && { echo "$dir"; exit 0; }
  exit 1
fi

if installed; then
  echo "$dir"
  exit 0
fi
if [ -n "${EMSDK:-}" ] && [ "$dir" != "$root/.cache/deps/emsdk" ]; then
  echo "tools/emsdk.sh: EMSDK=$dir holds no installed SDK (no emsdk_env.sh or emcc); next: unset EMSDK to install one into .cache/deps/emsdk, or install $EMSDK_VERSION there" >&2
  exit 1
fi
command -v git >/dev/null || { echo "tools/emsdk.sh: git is missing; next: make setup" >&2; exit 1; }
command -v python3 >/dev/null || { echo "tools/emsdk.sh: python3 is missing (the SDK's manager runs on it); next: make setup" >&2; exit 1; }
echo "tools/emsdk.sh: installing Emscripten $EMSDK_VERSION into $dir (about 1 GB, once)" >&2
mkdir -p "$(dirname "$dir")"
[ -d "$dir/.git" ] || git clone --depth 1 https://github.com/emscripten-core/emsdk.git "$dir" >&2
( cd "$dir" && ./emsdk install "$EMSDK_VERSION" >&2 && ./emsdk activate "$EMSDK_VERSION" >&2 )
installed || { echo "tools/emsdk.sh: the install of $EMSDK_VERSION left no emcc in $dir/upstream/emscripten; next: rm -rf $dir and run tools/emsdk.sh again" >&2; exit 1; }
echo "$dir"
