---
name: lift
description: "Use before reading GPL source in a session (one licence per session: `tools/lift.mjs read` and `check`), and before moving or rewriting code from one directory into another in gameengine2 (lifting a game's or a plugin's code up into a shared plugin or the engine, pushing it down, or bringing code in from outside), and for the GPL audit. The licence gate (`tools/lift.mjs plan`: direct, clean room or ask, from each side's LICENSE.md), the clean-room lift for GPL code going to an MPL-2.0 directory (the source files are off limits even though they are on disk), the similarity gate that proves a rewrite is far enough from what it replaces (`tools/similarity.mjs compare`: struct, rename, names, numbers, comments, translation; blind by default), the whole-tree audit of every MPL file against the GPL sources (`make gpl-audit`, CI's gpl-audit job), the trace audit of our GPL directories against the same sources, so no rewrite can be traced to what it was written from (`make gpl-trace`, gpl-trace-reviewed.json), the sources' manifest (gpl-sources.json) and the reviewed list (gpl-reviewed.json)."
---

# Lift: move code, or rewrite it, by what its licence allows

**THE ENGINE IS NEVER TAINTED BY GPL CODE.** The engine, Fall Line and the genre plugins are
MPL-2.0 so that a game on the engine keeps its own licence; one GPL routine in them would take that
away from every game (AGENTS.md § THREE LICENCE TIERS, ONE DIRECTION). Reading GPL code and writing MPL code
from it without the clean room's walls is NOT allowed, however small the piece, however different
the result looks. This skill is the gate in front of every move, and the audit behind it.

"Lift" here is moving code to a layer more games share: a game's piece up into a plugin or the
engine, a plugin's into the engine (AGENTS.md § ENGINE, PLUGIN OR GAME; the `plugins` skill owns
where each piece belongs). Which road the move takes is the licence's to decide, not the size of
the piece.

**Behaviour, not code, and a lift is a roadmap row.** A port brings a game's behaviour and
rewrites it in our structure, never its code (`docs/porting/README.md` § Behaviour, not code).
A clever idea found in a source that is worth lifting to the engine or a genre module, and any
lift from a GPL-3.0 game into a GPL-2.0-or-later module, is its own roadmap row (`docs/goals.md`)
and goes through the clean room (§ 3); it is never folded into the port that found it.

**Shared code only; a game takes it when the owner says so.** A lift gives the other games nothing by
itself: none of them includes the shared piece or registers a setting for it until the owner has
said yes for that game, so ask, naming the games that could use it (the `variables` skill's bullet on
lifted features).

Which rung code belongs on, and the audit that finds code sitting too high, are the `layering`
skill's; this skill moves it there across the licence line.

Read the lessons first: `make lessons ARGS=lift`. Load `plugins` beside it for any move, and
`clean-room` for a clean-room lift.

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: writing so nothing traces, reading a verdict, the manifest.
Each line there cost someone a round.

## 0. One licence per session

**A session that reads GPL source implements nothing outside the GPL modules of that same
licence.** GPL-2.0-or-later source (the classic Quake games) is read only for code in the
GPL-2.0-or-later directories; GPL-3.0-or-later source (Doom 3) only for GPL-3.0-or-later modules,
never for GPL-2.0 code; and no GPL source for anything on the MPL-2.0 side, in that session or
later in it. The tree's own GPL directories are GPL source too: a session that opens
`genres/shooter/` to work there records it like any other, as `--source=ge`. **One direction is open**
(the owner's decision, 2026-12-27): a session that has read THIS TREE'S OWN GPL-2.0-or-later code may
write GPL-3.0-or-later code, whose modules are built on it. An original's GPL-2.0 source is not
covered, whoever has read GPL-3.0 code writes no GPL-2.0 or MPL code, and whoever has read any
GPL-2.0 code writes no MPL code. The session is the unit, because what it has read stays in its context: a session
that has read one licence's source and is then asked for work elsewhere hands that work to
another session (the coordinator starts one), never does it "from the facts".

```sh
node tools/lift.mjs read GPL-2.0-or-later --source=<project>   # BEFORE the first file of it is opened
node tools/lift.mjs check                                       # in make precheck: changed code of that licence only
```

`read` records the licence in this checkout (`.cache/lift/read.json`, never committed); `check`
fails every changed code file (C, C++, WGSL, scripts) whose directory is under another licence,
and two licences read fail everything, but for our own GPL-2.0-or-later code beside GPL-3.0. Prose (docs, skills) and the build's file lists implement
nothing and pass. Reading permissive source needs no record. Planning work for another session
is not implementing: a GPL session may write a brief, never the code.

**The GPL-3.0 modules are fenced from searches** (`tools/licence-fence.mjs`): a search over all of
`games/shooters_edge/` prints `rtcw/`'s lines too, and such a session has read GPL-3.0 code.
`licence-fence.mjs on` (run by `tools/session-start.sh` and by `lift.mjs read GPL-2.0-or-later`) makes
`grep` and `rg` pass over every GPL-3.0 directory and its tests unless the command names it;
`lift.mjs read GPL-3.0-or-later` takes it down for the session that works there. Only the agent shell's own
`grep` and `rg` read ignore files: `timeout grep`, `xargs grep`, `find` with `cat`, `git grep`, `git diff`
and `git log -p` do not (`licence-fence.mjs on` prints what to end the git ones with). A new GPL-3.0 directory is one more line in the root `.ignore`
(`make agents-check` says so).

**The record writes itself** (`tools/licence-guard.mjs`): `lift.mjs read` is the declaration, but
nothing depends on remembering it.

- **The read hook.** `.claude/settings.json` runs `licence-guard.mjs hook` before every Read,
  Grep, Bash, Edit and Write. A read of a source file in a GPL tree outside this checkout (Read,
  Grep, a shell's `cat`, `sed`, `grep -r`, `rg`, `git show`, a `find -exec`, a recursive search of
  a folder that holds one) adds that tree's licence to `.cache/lift/read.json` and tells you what
  you may now change. A GPL tree is one whose nearest licence file names the GPL (version 3 for
  `Version 3`), a checkout whose git remote `gpl-sources.json` lists (`sources`, `checkouts`), or
  a source fetched into `.cache/gpl-sources/`. Listing names (`ls`, Glob), reading its prose
  (Markdown, text) and running the game (`make run`, its agent tools) record nothing.
- **The write guard.** Once a licence is recorded, the same hook denies a write (Write, Edit, a
  shell's `>`, `tee`, `sed -i`, `cp`, `mv`) of a code file under another licence, naming the clean
  room. Markdown passes everywhere: behaviour-only notes and briefs (`docs/clean-room/`) are prose.
- **The read refused.** A GPL read is denied while the checkout already changes code that licence
  would forbid: push that work, or read in another session.
- **The sweep.** A session started above this checkout (a project thread) never loads its
  settings, so `make precheck` first runs `licence-guard.mjs sweep`: the same rules over every
  tool call in the session's transcript (`CLAUDE_CODE_SESSION_ID`, `~/.claude/projects`), and
  then `lift.mjs check` holds the change to what was found.
- **The statement.** A project thread's container keeps no transcript, so there the sweep has
  nothing to read, and nothing is never "no reads": precheck stops until the session says what it
  has read. `node tools/lift.mjs read none` when it has seen no line of GPL source; else
  `lift.mjs read <spdx> --source=<project>` for each source (`--source=ge`: this tree's own). **For an
  original's source, read means any line that reached you**, a line in a search's results
  included. **For this tree's own GPL code it means a file you opened or changed** (whole or in
  part, a diff of it too); see Stray lines below. Still limit every search to the directories of your licence. The statement is kept
  under the session's id (`.cache/lift/said.json`): a restarted session, or another one in the
  same checkout, makes its own, while a recorded read keeps binding the checkout. Precheck's last
  line says which it stood on, the transcript or the session's word; put that line in the PR.

- **Stray lines of our own GPL code** (the owner's decision, 2026-12-27): lines of this tree's GPL
  directories that showed in a search's results or in a test's or a build's messages are not a read.
  `node tools/lift.mjs seen --source=ge` says them; it binds nothing, and precheck prints it for the
  pull request. It is refused for any other source. A session that recorded `read ... --source=ge`
  for stray lines alone corrects its own entry: `node tools/lift.mjs correct [<spdx>] --source=ge
  --reason="<which lines, and where they showed>"`. The entry stays in the record as corrected and is
  printed with its reason. A correction is refused for another source, another session's entry and
  anything the hook or the sweep recorded. An entry made by the tool's first version names no
  session: the session that made it adds `--mine` and says so in the reason, and the record keeps
  that the session was unknown and which one claimed it.
  Changing one of our GPL files counts as opening it. The owner's one exception (2026-12-27) is for
  three sessions named that day, which had changed a few lines without opening a file whole: they
  correct their entry too, and their reason says which lines and names that decision. Never write
  from a stray line: `make gpl-audit` holds the change either way.

This checkout's own GPL directories never set the record through the hook: a search of the tree
would reach them at every turn. Opening their code for MPL work is still the rule above, held by
you, and by `make gpl-audit` behind you. `node tools/licence-guard.mjs tree <path>` says which
GPL tree a path is in and why; `selftest` (in `make agents-check`) holds the cases.

**The tiers.** MPL-2.0 (the engine, Fall Line, the genre plugins but `shooter`, the tools and docs) is below
GPL-2.0-or-later (the classic formats, the move, the shooter and its kits, Shooter's Edge, the bots), which is below
GPL-3.0-or-later (a game module whose source is under version 3). A file never includes one of a higher tier, and a game
module never includes another module (`tools/check-plugins.mjs`); a game goes out under the highest tier it builds
(`cmake/Licence.cmake`, `BUILD-LICENCE.txt`). A new directory is MPL unless it holds a `LICENSE.md`.

**GPL source is read for GPL code.** Code for a GPL directory may be written by opening, searching and running source its
tier can take (GPL-2.0-or-later: the classic games' and community clients' "version 2 or any later version", and
permissive code; GPL-3.0-or-later also version 3, in its own module only). What is written is the behaviour in our own split, order,
names and data. Data a format or a protocol fixes (a checksum's table, a wire's layout) keeps its origin's copyright line in
the file's header beside ours; no routine is carried over. Everything else (GPL source for MPL code, the Quake 4 SDK,
unRAR, GPLv2-only or unlicensed code, version 3 for anything below its tier) goes through the clean room.

**End the git commands of a fenced session** with `-- . ':!games/shooters_edge/games/rtcw' ':!bot/rtcw' ':!tests/rtcw_*'`.

## 1. The gate: `tools/lift.mjs plan`

Before the first edit, and before you open the code that moves:

```sh
node tools/lift.mjs plan <from>... --to=<dir>               # code in this tree
node tools/lift.mjs plan --from-licence=<spdx> --to=<dir>   # code from outside, by its SPDX id
```

It reads the nearest `LICENSE.md` on each side (`tools/clean-room.mjs licence`: a directory is GPL
when its nearest `LICENSE.md` names GPL-2.0-or-later, MPL-2.0 otherwise; a file in `tests/` takes
the licence of the GPL plugin or game its name starts with, `tests/shooter_*`, and is MPL-2.0
otherwise, so a test or fixture of GPL code is named for it), lists the third-party
copyright lines the moving files carry, and answers:

| From → to | Road | Exit |
| --- | --- | --- |
| MPL-2.0 → MPL-2.0, GPL-2.0-or-later → GPL-2.0-or-later | **direct** | 0 |
| MPL-2.0 → a GPL directory (it is GPL from then on) | **direct** | 0 |
| Permissive (MIT, BSD, zlib, ISC, Boost, CC0) → anywhere; Apache-2.0 → MPL-2.0 | **direct**, its notice kept | 0 |
| LGPL-2.1-or-later → a GPL directory | **direct** | 0 |
| **GPL (any version) or LGPL → an MPL-2.0 directory** | **clean room** | 3 |
| GPL-2.0-only, GPL-3.0, AGPL, proprietary, no licence → anywhere | **clean room** | 3 |
| Apache-2.0 → a GPL directory; a licence the gate does not know | **ask** the person | 4 |

GPL code in our own GPL directories counts as GPL source even where we wrote it: much of it was
written by reading the classic games' GPL source, and nothing in the file proves which parts. A
file with a third-party copyright line (the gate prints it) certainly is. So a GPL file never
moves into an MPL directory, and never becomes MPL by an edit: its behaviour crosses only through
a clean room.

## 2. The direct lift

1. `git mv` the files and follow the `plugins` skill's § Move code between homes (includes,
   namespaces, tags, `docs/tree.md`'s table, the threads that edit them).
2. Keep every copyright line the gate printed, in each file that carried it.
3. A move changes no bits: every golden and every lab digest passes unchanged
   (`labs <id> --smoke --check-digests=tests/digests`). Change behaviour in a later PR.
4. A move into an MPL-2.0 directory runs `make gpl-audit` (precheck does it): an MPL file that
   resembles a GPL source fails it, wherever the file came from.

## 3. The clean-room lift: GPL code to an MPL-2.0 directory

The clean-room skill's walls hold, with one difference: **the source is already on your disk**, in
this checkout. The walls become rules you keep, and the checks below the proof:

1. **The source files are off limits.** The gate's list (the files of `<from>`, and everything
   their own tests, labs and goldens' generators hold) is not opened: no `cat`, `grep`, `sed -n`,
   `git log -p`, `git diff`, `git blame`, no editor and no search tool over them, and no
   "quick look at the signature". `make find` and `docs/index.md` give their files' one-line
   summaries, which are ours and safe. If you have read them already in this session, you are not
   the implementer: say so, and hand the implementation to another thread.
2. **A reader describes them.** Ask the coordinator for a reader thread with the clean-room
   skill's brief, the source named as "the files `<from>` on main of this repository". The reader
   answers `questions.md` in `/mnt/project-files/clean-room/<topic>/` in facts, screened by
   `node tools/clean-room.mjs screen`. Measurements cross as facts: a golden table holds the
   source's output, not its expression, so the reader may name the goldens whose bits the new code
   must match.
3. **You write our own** from the answers alone, in a design chosen before you write: our split
   into functions, our order, our data layout, our names (`write-code`). State it in the PR under
   **Design**.
4. **The similarity gate**, before the PR is ready:

   ```sh
   node tools/similarity.mjs compare --source=<from> --ours=<new files>
   ```

   It reads the source and prints only our side (each source function is `src#<n>`), so you may
   run it and read it. It must say PASS, or WARN with every warn explained in the PR. A FAIL is
   rewritten from the answers (never by looking at what it matched), then compared again.
5. **The audit and the record**: an auditor thread (the clean-room skill's audit brief) reads the
   source and our files, and may run `compare --show-source` to see what matched; its `audit.md`
   names only our side. Copy the crossing folder into `docs/clean-room/<topic>/` in the PR.
6. **Then the old code goes**: the GPL callers move to the new engine code, and the GPL files
   are deleted or kept only where their game still needs them, in a later step of the same PR.

## 4. The similarity gate: `tools/similarity.mjs`

```sh
node tools/similarity.mjs compare --source=<path>[,...] --ours=<path>[,...] [--json= --md= --html=] [--show-source] [--all]
node tools/similarity.mjs audit [--fetch] [--ours=<path>,...] [--html=<file>]   # make gpl-audit
node tools/similarity.mjs audit --side=gpl [--fetch] [--ours=<path>,...]        # make gpl-trace (§ 7)
node tools/similarity.mjs selftest
```

Both sides are split into functions (and each file's code outside them, where tables live), and
each function of ours is scored against the source functions nearest to it:

| Score | What it measures | Fails at |
| --- | --- | --- |
| `struct` | greedy string tiling over tokens with every name blanked: the share of either function covered by common runs of 10 tokens or more (a copy, renamed and reformatted) | >= 0.40 over >= 60 tokens, or 150 tokens however long |
| `rename` | over those runs, how consistently one of our names stands for one of theirs: near 1 is a systematic rename | (context) |
| `names` | the same tiling with names kept, case and underscores folded | >= 0.40 over >= 60 tokens |
| `numbers` | the longest run of the same distinctive constants in the same order (a table); small integers, powers of two, round numbers and steps that only continue a count add nothing | >= 6 |
| `comments` | comment phrases of five words in common | >= 4 |
| `translation` | the same control flow step for step (`skeleton`) with the runs between kept and renamed: a routine carried into another language's idiom | skeleton >= 0.70 over >= 30 steps, struct >= 0.20 over >= 80 tokens, rename >= 0.85 |

Warn sits below each (struct or names >= 0.25 over 35 tokens, 4 constants, 2 phrases, a
translation's skeleton with struct >= 0.12). Tokens count by evidence: a 10-token run found in 8
functions or more (a source's functions counted once per name, so a routine a game keeps in four
builds is still one routine) is an idiom (a cross product, a little-endian read, a switch
of names) and counts for nothing, and a run that repeats one pattern counts once. `selftest` holds
the gate to a ladder of disguises over one function: the verbatim copy, the copy renamed and
reformatted, the copy renamed with its statements reordered and its types changed, a table copied
under new names (all FAIL), the behaviour rewritten in our own design, and unrelated code (both
PASS).

**Calibrated on this tree** (2026-11-30, against Quake and Quake II): every MPL file passes (28
idioms reviewed); on the GPL side the gate catches the code known to follow the classic sources
(the checksum tables, the native game ABI, the brush trace's sweep, the fly move as a
translation). Quake III Arena joined on 2026-12-02 (its bundled zlib copy excluded: our deflate and
inflate follow the same RFC 1951): the MPL tree passes with 39 reviewed. Change a threshold or the idiom rule only with both runs, before and after, in the
PR: the MPL tree clean and the GPL side still caught.

The report is **blind** unless `--show-source` is given: our files, lines and functions, and
`src#<n>` for the source. A `--show-source` report names the source's files and functions; it is
for an auditor alone and never enters the tree, a crossing folder, a PR or a message to an
implementer.

## 5. The audit: every MPL file against every GPL source

`make gpl-audit` (`similarity.mjs audit --fetch`) fetches each source in
[`gpl-sources.json`](gpl-sources.json) at its pinned commit into `.cache/gpl-sources/`, takes
every tracked C and C++ file on the MPL-2.0 side (the vendored libm and third-party code aside),
and runs the gate over all of them at once. It is **strict**: an unreviewed WARN fails it as a
FAIL does. CI's `gpl-audit` job runs it on every pull request, in the queue and on main, and
`make precheck` runs it on the changed MPL-2.0 files (`--ours=<files>`: the whole side is still
read, so an idiom is counted as in the whole run; about 20 seconds), and whole when the audit
itself changes (its tool, its lists, the manifest; about four minutes).

When it flags a function of ours:

1. Read OUR function, never the source. If it is plainly an idiom or a coincidence (a formula, a
   table a standard defines, a switch of names, a test's run of checks), add it to
   [`gpl-reviewed.json`](gpl-reviewed.json) with its file, name, level and the reason in words
   about our code. A unit that rises above its listed level is flagged again, and an entry that no
   longer matches anything is stale.
   An entry goes stale when its code changes or goes, or when code anywhere makes its idiom common
   in our tree (a second UTF-8 encoder did). Precheck scores every listed unit beside the changed
   files, in all three lists, and is red with the lines to delete: delete them, whoever's change
   it was. CI fails on it too and prints the same lines. Another merge can make an entry stale
   between a pull request's checks and the queue: when the queue ejects yours for it, delete the
   lines, merge main in and arm it again.
2. Otherwise it is taint until shown not to be: tell the person, and either move the code to a GPL
   directory (when only GPL games use it) or rewrite it by § 3, with the source being whichever
   the auditor names.
3. Never list a unit to make a rewrite pass, and never raise a threshold to make the tree pass.

**Adding a GPL source** (a new classic game, a community client, a mod's source): add its entry
to `gpl-sources.json` (name, repository, pinned commit, licence, and `exclude`, directories or
single files, for vendor code that is not the GPL source itself) in the PR that first reads it for
this tree, and run `make gpl-audit` and `make gpl-trace` in that PR. A source that grew out of a
game already listed (a community client, a server, a mod) says so with `forkOf: <that game's
name>`: its own code counts toward what is an idiom, the code it carries of its game does not, so
listing a fork never hides a trace to the game it came from. A source not in the manifest is a
source the audits cannot see. The manifest holds the three classic games' releases and the
community clients, servers and mods read for their ports.

## 6. The tree audit: our own code across the licence line

Our GPL directories are GPL source too (§ 1), so code copied out of them is held like code copied
from a classic game. `make gpl-tree` (`tools/similarity.mjs tree`) splits every tracked C and C++
file by its licence and compares three pairs, function by function: MPL-2.0 against
GPL-2.0-or-later, MPL-2.0 against GPL-3.0-or-later, and GPL-2.0-or-later against GPL-3.0-or-later
(a pair with an empty side is skipped: no GPL-3.0 module exists before M66). CI's `gpl-audit` job
runs it whole (about five minutes); `make precheck` runs it on the changed C and C++ files
(`--ours=<files>`, about 15 s), against the whole of the other side, both ways for the GPL pair.

- **Its verdict is the shape, not the vocabulary.** Both sides are written in one house style over
  one engine API, so shared names, comment phrases and control flow alone never flag here; a fail
  is a renamed-token run covering 40 % of a function (60 tokens or more), a translation, or six
  distinctive constants in order. A warn is listed and never fails.
- **A hit is settled by which side came first** (`git blame` both units): MPL code that a GPL
  directory took is allowed (§ 1's table) and listed in `.agents/skills/lift/tree-reviewed.json`
  with that reason. When the GPL side is older, or came in the same commit, the entry carries
  `"open": true`: it prints as OPEN on every run, without failing other changes, until our side is
  rewritten through the clean room (§ 3, then the entry goes) or a reviewer writes why it is an
  idiom. A new hit that is not listed fails.
- Units are matched by file and name, so a file's `TEST`s share one entry: a new copied test in a
  listed test file shows only when it scores above the listed level.

## 7. The trace audit: our GPL code against the sources it was written from

**A REWRITE IS VASTLY DIFFERENT FROM ITS SOURCE.** The GPL directories are GPL so that a session
may learn a game's behaviour by reading its source, never so that the source's code may be carried
over: what lands is the behaviour in our own structure (`docs/porting/README.md` § Behaviour, not
code), and nothing in it should be traceable to the routine it was learnt from. `make gpl-trace`
(`similarity.mjs audit --side=gpl --fetch`) holds that: every tracked C and C++ file on the GPL
side (the tests named for a GPL plugin and the working area's harnesses included) against every
source in `gpl-sources.json`, by § 4's scores and verdicts, as strict as § 5: an unlisted WARN
fails as a FAIL does. CI's `gpl-audit` job runs it whole on every pull request; `make precheck`
runs it on the changed GPL files (`--ours=<files>`: the whole GPL side is still read, so an idiom
is counted as in the whole run; about 20 seconds), and whole when the tool or its lists change
(about four minutes).

When it flags a function of yours (you are in a session of that licence, § 0):

1. **Rewrite it, from the behaviour.** Close the source. Choose the design first: our split into
   functions, our order of steps, our data layout, our names, the engine's own helpers
   (`write-code`). The goldens and the labs hold the behaviour while the shape changes. Run
   `make gpl-trace ARGS=--ours=<file>` until it passes. Never edit toward a pass by looking at what
   matched (shuffling statements, renaming): the selftest's ladder catches those, and it is still
   the source's routine.
2. **Data that a format or a protocol fixes** (a checksum's table, a wire's field order, the
   layout of an interface that existing mods are built against), or that a game's own content
   and picture fix (a model's frame numbers, a colour, an item's counts), cannot differ and still
   work. Hold it in a table apart from the code that reads it, so the code can pass. List
   it in [`gpl-trace-reviewed.json`](gpl-trace-reviewed.json) with its file, name, level and the
   reason in words about our code; keep its origin's copyright line in the file's header. Code is
   never listed this way: only the bytes something outside the tree depends on.
3. **A trace that waits for its rewrite** is listed with `"open": true` and the roadmap row that
   owns it (`"row"`): it prints as OPEN on every run and fails nothing, and its entry goes in the
   PR that rewrites it. The traces found on 2026-12-02 (170 units of 22,459, 42 fail and 128
   warn, against the classic games and the community sources) are listed this way under M72a to
   M72d. A NEW rewrite is never listed as open: it lands passing.
4. A reviewed entry that no longer matches anything is stale and fails the run: delete the lines
   it names. An open entry that no longer flags prints as GONE and fails nothing: delete it when
   you next change the list.

A source the manifest does not list is a source this audit cannot see: a community client or a
mod read for a port joins `gpl-sources.json` in the PR that first reads it (§ 5), and both audits
run against it from then on. A threshold or the idiom rule changes only with this run, the MPL
audit's and the selftest before and after in the PR.

## Rules

- **The gate before the first edit**, and its road named in the PR description.
- **No GPL text in MPL files**: no copyright line of a GPL source, no comment carried over, no
  table copied, in any file the gate calls MPL-2.0.
- **GPL is the precaution, not the permission.** Code in a GPL directory is still a rewrite in our
  own structure and passes `make gpl-trace` (§ 7); the licence is there in case a resemblance was
  missed, never so that one may be kept.
- **The similarity report is evidence, not permission.** A PASS shows the rewrite is not a copy;
  it does not excuse a rewrite made by reading the source. The walls come first.
- **A miss is a new check.** A resemblance a person finds that the gate passed is a new rule or a
  new selftest case in `tools/similarity.mjs`, in the PR that found it.
