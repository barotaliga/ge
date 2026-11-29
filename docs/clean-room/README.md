# The clean-room record

Every round of questions and answers that crossed from a clean-room reader to an implementer, kept
as the proof of what crossed and nothing more (`clean-room` skill). A source the code may not derive from (GPL source for an MPL-2.0
directory, or a licence not compatible with GPL-2.0-or-later) is read only by a reader in a separate session; these files are all that reached
the implementer, plus the record of what was read.

One folder per topic, `docs/clean-room/<topic>/`, copied unchanged from the crossing folder
(`/mnt/project-files/clean-room/<topic>/`) and never edited afterwards:

| File | Written by | Holds |
| --- | --- | --- |
| `questions.md` | the implementer | the numbered questions, in words, calling the source "the reference" |
| `answers.md` | the reader | the answers as facts, each marked read, measured, derived or open; no code, no name of the source |
| `source.md` | the reader | what was read: source, release, licence, every spelling of its name; the implementer never opens it |
| `audit.md` | the auditor | per file of ours, `no resemblance` or `resembles` with the place in our file |

`make agents-check` screens every record (`node tools/clean-room.mjs check`).

## Topics

None yet.
