#!/usr/bin/env bash
# Holds the agent guidance's STRUCTURE (CI's `agents` job, `make agents-check`):
#   - every tool-specific guidance file is a symlink onto AGENTS.md, and every
#     tool skills dir a symlink onto .agents/skills — one source, no drift;
#   - every skill dir has a SKILL.md whose front-matter `name` is its dir;
#   - AGENTS.md lists every skill and every doc and nothing that does not exist, and stays short;
#   - docs/tree.md's rows say what a directory is for in one short line;
#   - no source file passes the 2000-line cap, and one past 1000 lines is warned about (both name the split-big-files skill);
#   - every source file carries its ge: tag block (docs/index.md is written)
#     (tools/agents-index.mjs), and every lesson fragment is well formed
#     (tools/skill-lessons.mjs);
#   - the clean room's checks pass their selftest, and every kept record under docs/clean-room/
#     passes the answer screen (tools/clean-room.mjs);
#   - every plugin keeps the plugin contract (tools/check-plugins.mjs);
#   - every roadmap row's file has its header, and no table lists the rows (tools/check-goals.mjs,
#     which writes docs/roadmap.md);
#   - the porting checklist names every finished row, and only members and tests that exist
#     (tools/port-features.mjs);
#   - every lab's LabSpec reads off its source, and no table lists the labs (tools/check-labs.mjs,
#     which writes docs/lab-list.md).
#
# ge:summary The agent guidance's structure check (make agents-check)
# ge:keywords ci check agents symlinks skills router line-cap
# ge:skill write-code
set -euo pipefail
cd "$(dirname "$0")/.."
fail=0
err() { echo "agents-check: $*" >&2; fail=1; }
warn() { echo "agents-check: warning: $*" >&2; }

link() {  # path, exact target
  if [[ ! -L "$1" ]]; then err "$1 must be a symlink to $2"; return; fi
  [[ "$(readlink "$1")" == "$2" ]] || err "$1 -> $(readlink "$1"), want $2"
}
link CLAUDE.md AGENTS.md
link GEMINI.md AGENTS.md
link .cursorrules AGENTS.md
link .github/copilot-instructions.md ../AGENTS.md
link .claude/skills ../.agents/skills
link .gemini/skills ../.agents/skills

skills=()
for dir in .agents/skills/*/; do
  name="$(basename "$dir")"
  # A `<name>-private` skill is a person's own, git-ignored (it holds their paths): never checked.
  [[ "$name" == *-private ]] && continue
  skills+=("$name")
  file="$dir/SKILL.md"
  [[ -f "$file" ]] || { err "$file missing"; continue; }
  got="$(sed -n 's/^name: *//p' "$file" | head -1)"
  [[ "$got" == "$name" ]] || err "$file: name '$got' != dir '$name'"
  grep -q '^description: ' "$file" || err "$file: no description"
  [[ -d "$dir/.lessons" ]] || err "$dir.lessons/ missing"
  grep -q "^- \`$name\`: " AGENTS.md || err "skill '$name' is not in AGENTS.md § Skills: add a line, - \`$name\`: when to load it, in a few words"
done

# Every skill listed in AGENTS.md exists.
while read -r name; do
  [[ -d ".agents/skills/$name" ]] || err "AGENTS.md lists the skill '$name' but .agents/skills/$name does not exist"
done < <(sed -n '/^## Skills/,/^## Docs/p' AGENTS.md | sed -n 's/^- `\([a-z0-9-]*\)`.*/\1/p')

# AGENTS.md is read whole by every session, so it stays short: how to do a thing is a skill's.
size=$(wc -c < AGENTS.md)
(( size <= 14000 )) || err "AGENTS.md is $size bytes (cap 14000, it is read by every session): move the how-to into the skill that owns it, a directory's row into docs/tree.md"

# Every doc is in AGENTS.md's index.
while read -r f; do
  grep -q "($f)" AGENTS.md || err "$f is not in AGENTS.md § Docs: add it to the row of its subject"
done < <(git ls-files --cached --others --exclude-standard 'docs/*.md' | grep -E '^docs/([^/]*|[^/]*/README)\.md$' | grep -v '^docs/goals/')

# docs/tree.md's rows stay short and name directories, not files, so parallel pull requests do not
# all edit them: a file's entry is its own ge:summary.
while read -r row; do
  err "docs/tree.md's row is ${#row} characters (cap 240): say what the directory is for, not its files (their ge:summary is their entry): ${row:0:60}..."
done < <(grep '^| `' docs/tree.md | awk 'length > 240')

while read -r f; do
  n=$(wc -l < "$f")
  (( n > 1000 )) || continue
  grep -q 'agents:allow-large-file' "$f" && continue
  if (( n > 2000 )); then
    err "$f has $n lines, over the hard cap of 2000: load the split-big-files skill and split it by subject into files of 500 to 800 lines, bringing it below 1000 (\`agents:allow-large-file: <reason>\` is only for generated data or a vendored library)"
  else
    warn "$f has $n lines, past 1000: split it by subject into files of 500 to 800 lines with the split-big-files skill, in a PR of its own (the hard cap is 2000)"
  fi
done < <(git ls-files --cached --others --exclude-standard '*.cpp' '*.hpp' '*.h' '*.mjs' '*.sh' '*.cmake' 'CMakeLists.txt')

node tools/agents-index.mjs --check || fail=1
node tools/check-plugins.mjs || fail=1
node tools/check-goals.mjs || fail=1
node tools/port-features.mjs || fail=1
node tools/check-labs.mjs || fail=1
node tools/skill-lessons.mjs --check || fail=1
node tools/clean-room.mjs selftest >/dev/null || fail=1
node tools/clean-room.mjs check >/dev/null || fail=1
node tools/similarity.mjs selftest >/dev/null || fail=1
node tools/lift.mjs selftest >/dev/null || fail=1
node tools/licence-fence.mjs selftest >/dev/null || fail=1
node tools/licence-guard.mjs selftest >/dev/null || fail=1
node tools/change-scope.mjs selftest >/dev/null || fail=1
node tools/clean.mjs selftest >/dev/null || fail=1

(( fail == 0 )) && echo "agents-check: ok (${#skills[@]} skills)"
exit $fail
