---
name: start-work
description: "Use before beginning any task in gameengine2, before edits. Confirms a clean tree, syncs with origin/main, sets up the porting references when the task ports, and names the milestone row (docs/goals/<row>.md) the task serves, then finds what already exists (make find, the skills' lessons)."
---

# Start work

Run this preflight before you start the task. You may read files to find your way
first, but make no edits until the preflight passes.

## 0. The machine

In a cloud container run `tools/session-start.sh` first: it installs the tools and starts a first build in the background
(the hook that does it fires only when the session starts in this checkout). `make build`, `make test` and precheck wait
for it. Everything here runs on Linux with no GPU and no screen. A Mac is used only for what that cannot do (GPU timings,
Metal, playing by hand): then say so, and open an issue labelled `needs-mac` with the exact commands, what to look at and
what to paste back; never because a Mac would be faster.

## 1. The tree

```sh
git status --short --branch
git branch --show-current
```

- A dirty tree is the user's work until you prove otherwise. Never reset, stash or
  delete it to get a clean tree. If you cannot tell who owns it, ask.
- If a merge or rebase is in progress, finish or abort it before anything else.

**Before the first search**, `node tools/licence-fence.mjs on` keeps `grep` and `rg` out of the
GPL-3.0 module (`games/shooters_edge/games/rtcw/`): a session that has read a line of it may write no
GPL-2.0 and no MPL code. It says what it does not hold (`timeout grep`, `xargs grep`, `git grep`, `git diff`).
A session whose task is that module skips it (`lift` skill § 0).

## 2. Sync

```sh
git fetch origin main
git rebase origin/main          # on a feature branch; on main: git merge --ff-only origin/main
```

If the branch's PR is already merged, restart the branch from `origin/main` and do not
stack new commits on merged history.

## 3. The references (porting tasks only)

A task that carries a module over, or regenerates a golden table, clones the read-only
reference sources beside the checkout: `porting/README.md` § The references has the
commands. Never commit, push or comment there.

## 4. The row

Run `make index` and open `docs/roadmap.md` (the table generated from the rows' files,
`docs/goals/<row>.md`; the goals themselves are `docs/goals.md`), and name the milestone row this
task serves. If no row fits, the
task is probably out of scope (G4), so ask before you build it. A task that adds a NEW row claims
its number before anything else: `build/<preset>/ge goals claim "<what the row is>"` (`--under=M17`
for a letter under one; `--exit="<text>" --labs=<lab,...>` fill those cells in the same step) writes
the row's file `docs/goals/<row>.md` (`Status:`, `Milestone:`, `Exit:`, `Labs:`, then notes), pushes it to your branch at once and checks every branch, so two
threads starting together never take the same number; a new row edits no shared table. Before
the tree is built, `node tools/goals-free.mjs [<row>]` answers the same next free row and
`node tools/goals-free.mjs --claim "<what>"` (the same flags) claims it, with no build. Then load the skill
`AGENTS.md` routes the subject to, plus `write-code`.

## 5. What already exists

```sh
make find Q="<the task's nouns> <identifiers>"   # files, skills, lessons, the porting map
make lessons ARGS="<skill> --scope=<the dir you will edit>"     # per loaded skill
make labs                                                        # the labs of your subject
```

Run the subject's labs now with `--tag=before`, so the PR can show `--compare=before` (the
`labs` skill).

`make index` writes `docs/index.md`, every file with its summary (gitignored, so run it in your
checkout); `porting/map.md` says which reference
modules are already ported. Read the lessons of each skill you loaded before the first edit (the
`skill-reflection` skill, OPEN).

Then decide each piece's rung with the `layering` skill's checklist (engine, genre, kit, the
classic layer, the shell, a game module) before the first edit: a piece that sits too high is
written again by the next game.

## 6. The build works before you touch it

```sh
make test
```

If it is red before your change, that red is the first thing to fix or report.
