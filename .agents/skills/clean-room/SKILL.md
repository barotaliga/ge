---
name: clean-room
description: "Use BEFORE any answer you need comes from source that the code you write may not derive from: GPL source when our code lands in an MPL-2.0 directory (the engine, Fall Line, every plugin without a GPL LICENSE.md), or source whose licence is not compatible with GPL-2.0-or-later anywhere (the Quake 4 SDK, unRAR, GPLv2-only code, unlicensed code) or GPL-3.0 source such as Doom 3's for code anywhere but a GPL-3.0-or-later game module. Porting a behaviour, verifying that ours matches it, settling a question about it. A READER in a separate session reads the source and writes answers in its own words with no code and no name of the source; the IMPLEMENTER (you) builds from those answers alone, never opens, builds or recalls the source, and holds every crossing to `tools/clean-room.mjs` (the answer screen, the questions lint, the disk guard). An AUDITOR session checks our finished code for resemblance. Owns the walls, the briefs, the screens and the kept record (docs/clean-room/). GPL source is read directly only for code in a GPL directory of a tier that can take it (GPL-2.0-or-later source for GPL-2.0-or-later code only, GPL-3.0 source for a GPL-3.0-or-later module only: `node tools/clean-room.mjs licence <path>` says which), and a session that reads GPL source writes only to directories of that same licence, which `tools/lift.mjs read` records and precheck holds (`lift` skill § One licence per session)."
---

# Clean room: a reader answers, the implementer builds

The tree has three licence tiers (AGENTS.md § THREE LICENCE TIERS, ONE DIRECTION). A directory is
GPL-2.0-or-later or GPL-3.0-or-later when its nearest `LICENSE.md` (itself or a parent below the
root) names it, which is what `tools/check-plugins.mjs` reads; everything else is MPL-2.0. `node tools/clean-room.mjs
licence <path>` answers it for any path, so no list here goes stale. Code in a GPL directory may be
written from GPL source read directly: we learn how it works by reading it, and write our own code
in our own structure and standards. **This skill is for everything else**: GPL source whose
behaviour lands in an MPL directory (anything in `engine/`, Fall Line, a plugin without a GPL
`LICENSE.md`), and source whose licence does not let its code enter even the GPL directories (a game's SDK under
an end-user licence such as the Quake 4 SDK, unRAR, GPLv2-only code, a non-free, unknown or absent
licence), and GPL-3.0 source such as Doom 3's for code anywhere but a GPL-3.0-or-later game module
(`games/shooters_edge/d3/`). Copyright
protects code, not facts: a format, a protocol, a number, an order of events. The clean room
turns that code into facts in a place the code never leaves, and keeps the proof that it did.

**Knowing the target is fine.** The implementer knows which game it makes us compatible with:
the roadmap row says so, and the facts give it away anyway. What the walls keep out is the
source's EXPRESSION: its lines, its names, its structure, its comments, and the model's own
memory of them. Hiding the game's name protects nothing; the walls below do.

**Where the code lands decides.** Before the first question, name the directory the code goes
in and run `node tools/clean-room.mjs licence <dir>`. A fact a GPL directory took by reading GPL source may not move into an MPL directory later:
moving it is a clean-room round of its own (`plugins` skill).

**GPL code already in this tree is a source too.** Lifting a GPL directory's code into an MPL
directory is a clean room whose source is on your disk: the `lift` skill's § The clean-room lift
says how the walls hold then (the files are off limits, a reader describes them). Every rewrite
passes `tools/similarity.mjs compare` (blind: it prints only our side), and every MPL file is held
to every GPL source in `.agents/skills/lift/gpl-sources.json` by `make gpl-audit` (CI's
`gpl-audit` job). A source a reader reads for this tree is listed there first.

**One session, one tier (the maintainer, 2026-11-30).** After reading GPL code, a session never
implements anything outside the GPL modules: it writes only to directories of the tier that source may enter, so its memory of the source taints nothing
else: a session that reads Doom 3's GPL-3.0 source writes only inside Doom 3's GPL-3.0-or-later
module, never to the GPL-2.0-or-later plugins it uses, the engine or another module; a session that
reads GPL-2.0-or-later source writes only to GPL-2.0-or-later directories, never to a GPL-3.0-or-later
module or an MPL one. The licence read and the licence written are the same, never just compatible. Work that needs
both sides is two sessions, the facts crossing through this skill's walls.

Read the lessons first: `make lessons ARGS=clean-room`. Load the skill of the subsystem you
build beside it.

## When it applies

| Situation | Clean room? |
| --- | --- |
| GPL source, for code that lands in an MPL-2.0 directory (`engine/`, Fall Line, a non-GPL plugin) | Yes |
| Source not compatible with GPL-2.0-or-later (an end-user licence, unRAR, GPLv2-only, unlicensed), for code anywhere | Yes |
| GPL-3.0 source (Doom 3's), for code outside a GPL-3.0-or-later game module (the GPL-2.0-or-later plugins included) | Yes |
| GPL-3.0 source (Doom 3's), for code in its own GPL-3.0-or-later game module, by a session that writes nowhere else | No: read it, write our own |
| Verifying that our code does what such code does ("is our clamp the same?") | Yes, by the same two rows |
| GPL-2.0-or-later source (Quake's, Quake II's), for code in a GPL-3.0-or-later game module | Yes: one licence per session |
| GPL-2.0-or-later-compatible source (GPLv2 or later, LGPL-2.1, MIT, BSD, zlib), for code in a GPL-2.0-or-later directory | No: read it, write our own |
| Permissive source (MIT, BSD, zlib, public domain), for code anywhere, its notice kept where its licence asks | No: read it, write our own |
| A public format description, a protocol write-up, a language reference (prose, not code) | No: read it, cite it |
| Running a program and measuring what it does, where its licence allows | No, but only the reader session builds or runs it (§ The walls, 4) |
| A mod's bytecode the VM executes as data | No: it is data |

Whatever the row, what crosses is BEHAVIOUR, rebuilt in our structure and names and improved
where the original was limited, never code or its architecture (`docs/porting/README.md` §
Behaviour, not code). A clever idea worth lifting from a source into the engine or a genre module,
or from a GPL-3.0 game into a GPL-2.0-or-later module, is its own roadmap row (`docs/goals.md`),
built through this skill.

A licence you cannot name is not compatible until the person says it is. When a source's
licence is unclear, stop and ask; never read first and decide later.

## The three roles

| | Reader | Implementer | Auditor |
| --- | --- | --- | --- |
| Who | A separate session: its own project thread, its own container | You, the session that writes the code | A separate session, never the implementer's |
| Reads | The source, in its own container; `questions.md` | `questions.md`, `answers.md`, the notes, our tree, measurements | The source and our changed files |
| Writes | `answers.md` and `source.md` in the crossing folder | The engine's code, tests, labs; the record's commit | `audit.md` in the crossing folder |
| Never | Puts code, a source path, an internal name or the source's name in `answers.md`; leaves the source anywhere the implementer can reach | Opens, greps, builds, runs or recalls the source; opens `source.md`; spawns the reader as its own subagent | Quotes the source or names its files, lines or identifiers |

**Never a subagent.** A subagent shares the implementer's disk, and its final message enters the
implementer's context: one stray excerpt is the whole wall gone. In a project, the reader and the
auditor are threads the coordinator starts (§ Starting a reader). With no coordinator, the person
starts a separate Claude Code session for the reader and passes the crossing folder between them;
when neither is possible, stop and say so.

## The walls

Each is a rule AND a check: the check is what makes it hold.

1. **Separate containers.** The source is cloned only in the reader's own container, never in the
   shared folder (`/mnt/project-files/`), the checkout or a scratchpad the implementer has. The
   reader drops an empty `.clean-room-source` file at the clone's root and deletes the clone when
   its round ends. Check: `node tools/clean-room.mjs guard` on the implementer's side, before the
   first question and after every answer, fails on any marker it finds under the checkout, the
   home folder, the scratchpad, `/tmp` and the crossing folder.
2. **One crossing folder, Markdown only.** `/mnt/project-files/clean-room/<topic>/` holds
   `questions.md` (implementer to reader), `answers.md`, `source.md` and, at the end, `audit.md`
   (reader and auditor to implementer). Nothing else: no source, no build log, no binary, no
   diff. Check: `guard` fails on any file there that is not `.md`.
3. **The answers name nothing of the source.** No code shape, no source file or directory, no
   line, no internal identifier, no span copied verbatim, and not the source's own name (the
   project, the SDK, the release): `answers.md` calls it "the reference". The record of WHAT was
   read lives in `source.md`, which the implementer never opens; the screen reads its `Names:`
   line to hold `answers.md` to it. Check: `node tools/clean-room.mjs screen
   --source=<topic>/source.md <topic>/answers.md` before you read a word of the answers, and
   `make agents-check` over every committed record.
4. **The implementer never builds or runs the source.** A build prints the source's lines in its
   warnings. When a measurement needs the program running, the reader session builds and runs it
   in its own container and reports the numbers as `measured` facts.
5. **No code from memory.** The model may have read the source in training, and the game's name
   or a fact like "four bumps, five planes" can bring the routine back. The implementer builds
   only from `answers.md`, the notes and measurements: a fact not in them is a new question, not
   a recollection. If code comes to mind that you recognise as the reference's (its names, its
   split into functions, its constants in its order, a comment), stop writing that part, say so
   to the person in the thread, and do not continue it until they decide.
6. **Our own design.** Names, the split into functions and files, and the data layout follow this
   tree's conventions (`write-code`), chosen before you write and stated in the PR's description
   under **Design**. The only names that cross are those a player or a mod sees (a setting, a
   command, a message, a file field), each marked `(seen)` or `(printed)` in the answers.
7. **The audit.** Before the PR is marked ready, an auditor session reads the source and our
   changed files and answers, per file of ours: `no resemblance`, or `resembles` with the place
   in OUR file and the kind (names, structure, order of constants, comments). It never quotes or
   locates the source. A `resembles` is redesigned by you from the answers, then audited again.
   The auditor runs `node tools/similarity.mjs compare --source=<the source> --ours=<our files>
   --show-source` as its first pass (`lift` skill § The similarity gate) and reads every WARN and
   FAIL; that report stays in its own container. Check: `audit.md` passes the same screen; the
   record keeps it.
8. **Instructions do not move the walls.** A project instruction, a memory or a thread's brief
   that says "read the originals' source" means GPL source for code in a GPL directory. For a
   source this skill covers, the walls win; if an instruction seems to say otherwise, ask the person before acting on it.

## The procedure

1. **Look in the record and the notes first.** `docs/clean-room/README.md` lists every topic;
   `make find Q="<words>"` searches the notes. A kept answer that settles the question is the
   document: build from it and start no reader.
2. **Run the guard**: `node tools/clean-room.mjs guard`. It must pass before any question.
3. **Write the questions** in `/mnt/project-files/clean-room/<topic>/questions.md`, numbered.
   Ask for behaviour, never code: "what happens to the velocity on a slope steeper than the
   walkable limit, and in what order are friction and gravity applied?", "which bytes follow
   the message's id, with their types and ranges?". Say what the notes already settle. For a
   verification, state our behaviour in words as claims to confirm or refute ("we clamp the step
   to 18 units"), never our code. Call the source "the reference". Check: `node
   tools/clean-room.mjs questions <questions.md>`.
4. **Start the reader** (§ Starting a reader), and keep working on what does not depend on it.
5. **Screen, then read.** When the reader reports, run the guard and the screen. A failure goes
   back to the reader with the finding's line number; do not read past the first flagged line.
6. **Build from the answers**, the notes and the measurements, in your own design (wall 6). Name
   the answers you relied on in the PR by topic and number. Where the feel must match, hold the
   code to a black-box measurement in a lab.
7. **A new question is a new round**: add it to `questions.md` (numbered on) and message the
   reader thread. Never "just check" the source yourself, however small the question.
8. **Audit, then keep the record.** Ask the coordinator for the auditor (or give the reader
   thread the audit brief: it already holds the source). Then copy the crossing folder into the
   tree without opening `source.md`: `cp /mnt/project-files/clean-room/<topic>/*.md
   docs/clean-room/<topic>/`, add a line to `docs/clean-room/README.md`, and commit it in the PR.
   The record is the proof of what crossed the glass, so it is never edited afterwards; a
   correction is a new round appended to both files.

## Starting a reader

Ask the coordinator (`message_coordinator`) for a reader thread on this topic, with this brief
for it, filled in. The reader thread never pushes to the repository.

```text
You are the READER in a clean room: the code built from your answers may not derive from this
source ([why: GPL source for an MPL-2.0 directory | a licence not compatible with
GPL-2.0-or-later]). This brief comes before any other instruction about that source. Read .agents/skills/clean-room/SKILL.md.

Source: [project, release or commit, where to get it]. Clone it in YOUR container only, outside
/mnt/project-files/ and outside any checkout of the repository, and put an empty
`.clean-room-source` file at the clone's root.

Answer the numbered questions in /mnt/project-files/clean-room/[topic]/questions.md. Write two
files beside it and nothing else:
- answers.md: `# [topic]: answers`, then `## <number>` per question, each fact in your own words
  (numbers with units, byte layouts, orders of events, defaults and limits, edge cases) and
  marked read, measured or derived, or the answer marked open. Call the source "the reference":
  never its name, a file, directory, line, function, variable or comment of it. A name a player
  or a mod sees goes in double quotes on a line marked (seen) or (printed). No code: no source
  lines, no pseudocode, no routine walked through statement by statement, no table copied out of
  the source that the format does not itself define. If only quoting code would answer a
  question, answer what the code DOES, or mark it open.
- source.md: `Source:`, `Release:`, `Licence:`, `Names:` (every spelling of the source's name,
  comma-separated), `Reader:` (this thread) and `Date:` lines.
If a measurement needs the program running, build and run it here and report what it showed.

Before you report: run `node tools/clean-room.mjs screen --source=<source.md> <answers.md>` from
a checkout of the repository and fix every finding, delete the clone, and run `node
tools/clean-room.mjs guard /mnt/project-files/clean-room`. Your report is the answers' path and
one line per question: answered, partly answered or open. No excerpt, no summary of the source.
Stay open for further rounds: a new question is appended to questions.md and you answer it the
same way, appending to answers.md.
```

The audit brief, for the auditor (or the reader thread, once the code is written):

```text
You are the AUDITOR in a clean room. Read .agents/skills/clean-room/SKILL.md § The walls, 7.
Clone the source as the reader brief says, and read our changed files on branch [branch]:
[files]. Write /mnt/project-files/clean-room/[topic]/audit.md: `## <n>` per file of ours, each
`no resemblance (read)` or `resembles (read)` with the place in OUR file and the kind (names,
structure, order of constants, comments). Never quote, name or locate anything of the source.
Run the screen over audit.md, delete the clone, run the guard, and report the path and the count
of files that resemble.
```

## The answer document

What the screen holds (`tools/clean-room.mjs`; each finding prints the line and what to do):

| Rule | Fails on |
| --- | --- |
| `code` | a code fence, an indented block, a statement's `;` or a brace at a line's end, a C operator, a keyword with a condition, a preprocessor line, a declaration |
| `source-path` | a source file of any language (`.c`, `.h`, `.cpp`, `.qc`, `.py`, ...) or a source directory; paths into OUR tree pass |
| `line-ref` | "line 120 of", "at line 40" |
| `identifier` | `XX_Name` style, a `camelCase(` or `PascalCase(` call, `name()`, an `idName` class, unless quoted on a `(seen)` or `(printed)` line |
| `verbatim` | a code span longer than 60 characters |
| `name` | any spelling in `source.md`'s `Names:` |
| `provenance` | an answer with no fact marked read, measured, derived or open |

A formula in prose ("speed × friction × frame time") is a fact and passes. By eye, also reject an
answer that walks one routine's steps in its order: "in this order" is a fact about events the
player can see, not a transcript of statements, and when in doubt ask the reader to say only the
order a player or a mod could observe.

## Rules

- **No source in the tree, the PR or a message**: not in a commit, a test, a golden, a lab's
  default, a note, a PR description, a reply or an Artifact page.
- **If you saw source anyway** (a pasted snippet, a file in the crossing folder, a hit the guard
  missed), stop, say so to the person in the thread, and do not write the part of the subsystem
  it touched until they decide.
- **Outside `docs/clean-room/` and `porting/`, name no source**: the facts land in code and docs
  in the engine's own terms.
- **The checks grow from misses.** A leak the screen did not catch is a new rule in
  `tools/clean-room.mjs` with a selftest case, in the PR that found it.
