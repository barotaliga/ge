---
name: commit
description: "Use to end every gameengine2 work session: run the gates, write a conventional commit, push the branch, open the PR with its milestone row and evidence, drive CI to green, and squash-merge once green. Also for anything about the merge queue: arming, holding PRs behind one (`queue-priority`), merging without CI (`skip-ci`), ejections and re-arms, stale runs, and a red test that may be a flake."
---

# Commit, push, PR, merge

## 1. Gates (cheapest first)

```sh
make fmt            # then: git diff, to see what it changed
make agents-check   # structure, ge: tags (writes docs/index.md), lesson fragments
make test           # debug preset, with ASan + UBSan
make test PRESET=release
make precheck       # last, before every push: CI's cheap gates as CI runs them (about 40 s warm)
```

`make precheck` (`tools/precheck.sh`) stops at the first red gate: fmt-check, agents-check,
libm-check, the fragments, the build, lint over what the change reaches since `origin/main`,
and the tests it reaches (`cli_diagnostics_test`, each changed test, each changed file's
`ge:test`). Those are the gates that cost the most CI rounds; run it after the last edit, every
push.

Its build is as wide as the change: `node tools/change-scope.mjs` prints `narrow <units>` for a
change that stays inside one game module, game, plugin, engine module or tests (then only those
files, their includers and the programs they link into are built), and `wide: <why>` otherwise
(`build` skill § One game, and only what a change reaches). A change kept inside its module is a
shorter precheck and a shorter merge queue run.

`make test` includes the `labs_smoke_*` slices: every lab, twice, against `tests/digests/`.

All of them must be green. A failure you did not cause is still yours to fix or report.
Before the gates, run the `skill-reflection` skill's CLOSE pass for every skill the session
loaded, so its lessons ship in this commit.

## 2. Public-repo check

Read `git diff --cached` once with one question: is anything here a secret, a personal
detail, or something you would not publish? No tokens, no e-mail addresses, no home
paths, no internal notes. Credentials belong only in GitHub secrets.

## 3. Commit

A conventional subject scoped by directory: `feat(core): port the noise module`,
`fix(render): …`, `docs: …`, `ci: …`, `test: …`. The body says what changed and why,
and which milestone row it serves.

## 4. PR

Push with `git push -u origin <branch>`. The PR title is a conventional subject (PRs are
squash-merged). The body contains:

- **Milestone**: the roadmap row, and the change made to its file (`docs/goals/<row>.md`) in this PR.
- **What**: the change, in a few lines.
- **Evidence**: the golden tests added (rows × functions, all bit-exact), and the labs of
  the subject run before and after (the `--compare` table and the captioned pictures that
  moved; the `labs` skill). If a lab's digest moved on purpose, say which and why.
- **Shared feature** (only when the PR builds or changes one that more than one classic game has): its row in
  `docs/porting/features.md`, in this PR: what it is, where it lives, what a new game hands in
  ("nothing" is an answer), how to see it working. Every game already in is connected, or named
  under Gaps there. Without the row the feature is not done and its milestone is not `done`.
- **ge wishlist**: the `ge` command or flag that would have made this easier, what it would answer and the steps it would
  have saved (`ge help` and the open rows first). A wish that recurs is a line in `docs/goals/ge-backlog.md`.
- **Pictures** of anything a player sees: a lab's shots, before and after side by side, on the page `ge lab publish <id>
  --before=before` writes, linked from here.
- **Next step**: the next open row.

## 5. Green, then merge

**Open the PR as a draft** (`gh pr create --draft`): a draft runs no CI. When the work is done,
merge `origin/main` into the branch (`build/<preset>/ge merge-main`: it settles retired files and
clashing lab digests and names the rest; no conflicts left), run `make precheck`, push, and only then
mark it ready (`gh pr ready <pr>`, or `POST .../pulls/<n>/ccr/ready_for_review`): that starts CI;
arm auto-merge after it. A PR that goes back to work in progress goes back to draft, **unless it is
in the merge queue**: leaving the queue (to draft, disarmed, closed) throws away the runs of every
entry behind it, 40 minutes of all 20 runners once. Let a queued PR land and fix the rest in the next
one; take it out only when it would break main.

CI is the gate. **After the push, check the PR every 15 minutes until it is merged**: schedule
the check-in (never a sleep loop), and on each one look at both its checks and whether it still
merges (`build/<preset>/ge ci <pr>` answers both: a conflict is an error finding, each red job's
log comes back as findings). A conflict means `ge merge-main`, resolve what it names,
`make precheck` and push; a red row means read its log, fix the cause and push. Never skip or
weaken a test, and never push an empty commit to re-run CI. Right after each push, arm squash
auto-merge on the PR: `main` merges only through GitHub's merge queue, and auto-merge is how a
PR joins it (`gh pr merge <pr> --auto --squash`; an agent tool that only "enables auto-merge"
may not enqueue on a queue base, so read the PR's state back after arming). CI runs no Linux
build, test or lint: `make precheck` is that gate, so a push without it lands unchecked on Linux.
A pull request runs the gates only; the queue adds the Linux GCC compile, and a job only the
queue ran ejects the PR with that job's log: fix it, push, and it queues again. Windows and macOS
run on main after it lands (below). Label a PR `full-ci` to run Windows, macOS, every Linux row,
the lint and the whole packaging before queueing a risky change (a compiler-sensitive one, a
build change, a big object on the stack, a file held open while it is deleted). A direct merge is
refused, so `ge ci <pr> --merge` on a queue base arms auto-merge instead and says so. `ge ci <pr> --wait`, run in
the background, is the check-in as one call: it returns when a check fails, the PR conflicts,
or every check is green. Then
name the next step to the user.

**The queue's hands** (`.github/workflows/queue.yml`): nobody disarms and messages other
threads' PRs by hand. To let one PR reach the queue before the rest (a structural change every
other branch must merge), label it `queue-priority`: every other PR that is armed but not yet
queued is disarmed and labelled `queued-hold`, with one comment, and released when no open PR
carries the label any more (it merged, closed or lost the label). A queued run that ended with
no failed job (cancelled or abandoned jobs only) releases the PRs it ejected, with a comment
naming the run; one with a real failure is yours to fix. RELEASED means re-armed with the
`QUEUE_TOKEN` secret when it is set, and otherwise a comment on the PR asking you to arm it:
then arm it at once (`gh api -X PUT repos/<owner>/<repo>/pulls/<n>/ccr/auto_merge -f
merge_method=SQUASH`). The workflow never arms or enqueues with its own token, because a queue
entry made with it never gets a CI run and stalls the queue behind it. With `QUEUE_TOKEN` (an
admin's) a `queue-priority` PR also JUMPS to the front once its check is green. Leave a
`queued-hold` PR armed-off; keep it clean against main. A PR that conflicts with main gets the
`merge-conflict` label and one comment on every push to main, even while it is only armed
(GitHub sends no event for that): merge main, precheck, push, re-arm; the label comes off by
itself. Never cancel a `merge_group` run to free runners: it ejects
every entry queued behind it.

**`skip-ci`**: a PR labelled `skip-ci` runs no CI on the PR, and in the queue only the Linux GCC
compiles (`linux-gcc` and `se-alone`, no tests: GCC's -Werror is what merged changes break), so it merges within
minutes of being armed. Any thread may label its own PR so, once `make precheck` is green and the
branch is clean against main: the precheck is then the only build and test it had. Every push to
main runs macOS, Windows and the Linux GCC release row, and nothing cancels it (a push that lands
meanwhile waits as the one pending run, replaced by a later one), and once a day at 05:00
Stockholm time the daily run adds every Linux row, the whole-tree lint and the whole packaging,
so what any PR breaks on another platform shows on main within the hour: a red main run opens (or adds to) the one `main-red` issue, names the
commits and comments on the PR it landed with, and the issue closes itself on the next green
main. Whoever's PR broke main fixes it first, in the next PR, before any other work on that
thread; a thread that sees `main-red` open does not label `skip-ci` until it closes.

**A red test that is not yours** (`.github/workflows/flakes.yml`): every failed run's failing tests
go into the `ci-ledger` issue, and a test that failed on two different PRs within a day gets a
`Flake: <test>` issue labelled `flake`, fed with every later sighting. Before you chase a red test
in your PR, look for its flake issue; if there is one, say so on your PR and rerun the failed job
once. The flake itself is fixed by whoever takes the issue, never skipped or weakened.
