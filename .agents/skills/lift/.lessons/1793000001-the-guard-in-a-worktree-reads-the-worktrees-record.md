---
title: The licence guard hook runs the project's checkout's script; for a session in a worktree it hands the call to that worktree's guard
date: 2026-12-09
scope: tools/licence-guard.mjs, .claude/settings.json
concepts: [licence-guard, hook, worktree, read-record]
---

`.claude/settings.json` runs `$CLAUDE_PROJECT_DIR/tools/licence-guard.mjs`, the main checkout's,
so every worktree session shared the main checkout's `.cache/lift/read.json`: one session's GPL
read refused another's MPL edits in a separate worktree. The hook now finds the checkout of the
event's `cwd`; when it is another checkout of this repository it runs that checkout's guard
(`GE_GUARD_DELEGATED` stops a loop), so each worktree keeps its own record and its own changed
files. The main checkout's copy must have this change (merged and pulled) before it takes effect.
A shell edit through an interpreter (`python3 - <<EOF`) is not seen by the hook at all.
