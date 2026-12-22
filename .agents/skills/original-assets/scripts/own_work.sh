#!/usr/bin/env bash
# IS THIS ASSET OUR OWN WORK? Holds a built asset's folder to the original-assets skill's wall, as far
# as a script can: its builders read no finished picture, mesh, sound or pack and no network, every
# script in the folder is named in the manifest (so the stamp covers it), nothing lies there that no
# builder made, the built file is credited, and a specification stands beside or above it. It
# cannot see a likeness: that is the judge's part (SKILL.md, step 6).
#
# usage: own_work.sh <asset folder>...      exit 0 when every folder passes, 1 on a fault, 2 on usage
#
# ge:summary The original-assets skill's check: a builder that reads no one's work, credited, specified
# ge:keywords original-assets provenance builder own-work credits specification manifest check
# ge:skill original-assets
set -euo pipefail

(( $# > 0 )) || { echo "usage: own_work.sh <asset folder>...; next: name a folder that holds an asset.txt" >&2; exit 2; }
faults=0
fault() { echo "own_work: $1"; echo "    next: $2"; faults=$((faults + 1)); }

# What brings a finished work into a builder: a loader's call, a file of such a kind, the network.
calls='images\.load|image\.open\(|import_scene|import_mesh|import_anim|wm\.(obj|stl|ply|usd|collada|alembic)_import|open_mainfile|libraries\.load|sounds\.load|imread|urlopen|urlretrieve|import (requests|urllib|socket)|from (requests|urllib|socket)'
kinds='\.(mdl|md2|md3|mdc|mds|iqm|spr|pak|pk3|wad|bsp|lmp|pcx|tga|png|jpe?g|bmp|webp|exr|hdr|blend|fbx|obj|stl|wav|ogg|mp3|flac)\b'

for dir in "$@"; do
  dir="${dir%/}"
  before=$faults
  manifest="$dir/asset.txt"
  if [[ ! -f "$manifest" ]]; then
    fault "$dir has no asset.txt" "write the manifest (assets skill, Building a model), or name the asset's own folder"
    continue
  fi
  # The scripts the model comes from: the folder's, and those the manifest names elsewhere.
  scripts=()
  while read -r s; do [[ -n "$s" ]] && scripts+=("$dir/$s"); done \
    < <(sed -nE 's/^(builder|source): *([^ ]+\.py) *$/\2/p' "$manifest")
  (( ${#scripts[@]} > 0 )) || fault "$manifest names no builder" "add its 'builder:' line"
  for s in ${scripts[@]+"${scripts[@]}"}; do
    [[ -f "$s" ]] || { fault "$manifest names $s, which is not there" "fix the line"; continue; }
    # Comments may name anything: only what runs is read.
    while IFS= read -r hit; do
      fault "$s:$hit reads a finished work" "make it from code in the builder; the wall lets nothing else in"
    done < <(sed -E 's/(^|[[:space:]])#.*$//' "$s" | grep -nEi "$calls|$kinds" || true)
  done
  while read -r f; do
    base="$(basename "$f")"
    case "$base" in
      *.py)
        grep -qE "^(builder|source): *$base *$" "$manifest" \
          || fault "$f is not in $manifest" "add 'source: $base', so a change to it makes the model stale" ;;
      asset.txt|*.glb|*.stamp|*.cpp|*.md|LICENSE*) ;;
      *) fault "$f was made by no builder here" "remove it, or make it in the builder" ;;
    esac
  done < <(git -C "$dir" ls-files --cached --others --exclude-standard . | sed "s|^|$dir/|")
  # The credit and the specification: here or in a folder above, up to the repository's root.
  root="$(git -C "$dir" rev-parse --show-toplevel)"
  credits="" spec="" at="$(cd "$dir" && pwd -P)"
  while [[ "$at" == "$root"/* ]]; do
    [[ -z "$credits" && -f "$at/CREDITS.md" ]] && credits="$at/CREDITS.md"
    [[ -z "$spec" && -f "$at/SPEC.md" ]] && spec="$at/SPEC.md"
    at="$(dirname "$at")"
  done
  name="$(basename "$dir")"
  if [[ -z "$credits" ]] || ! grep -q "$name\.glb" "$credits"; then
    fault "$name.glb has no credit" "add its row to the content folder's CREDITS.md, under this repository's own builders"
  fi
  [[ -n "$spec" ]] || fault "$dir has no SPEC.md beside or above it" "write one from .agents/skills/original-assets/SPEC.template.md"
  if (( faults == before )); then
    echo "own_work: ok $dir (${#scripts[@]} scripts read, spec ${spec#"$root"/})"
  fi
done
if (( faults > 0 )); then
  echo "own_work: $faults fault(s)"
  exit 1
fi
