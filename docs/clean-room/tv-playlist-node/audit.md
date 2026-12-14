# tv-playlist-node: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2643, branch `claude/project-thread-ua1ez5`, read read-only at head `f4a8620ae`.
Method: each of our six station files (the station's header, code and filling, its settings
header, and the gauge's header and code) and our test was compared with
`node tools/similarity.mjs compare`, run blind and one pair at a time, against the two files the
reference read covers (the client's playlist node, code and header). The test was also compared
against the reference's test. That makes 15 pairs. The code was also searched for every name in the
reader's record, case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| the station's header and code | no resemblance | 0 fail. Opening the sockets warns at 0.59 over 37 tokens (names 0, skeleton 0): a short bind of two addresses. Start, open and the frame warn at 0.35 or below (names 0.18 or below). The header's file scope warns at 0.31 with one comment phrase. |
| the station's filling | no resemblance | 0 fail. The list's lines warn at 0.45 (names 0.11); reading a list and an entry's line at 0.33 and 0.26. |
| the settings header | no resemblance | 0 fail. The file scope warns at 0.49 (names 0.15): the settings' fields. |
| the gauge's header and code | no resemblance | 0 fail, 0 warn. |
| our test | no resemblance | 0 fail, 0 warn. |

Names: no name from the reader's record is in our files.

Verdict: no resemblance at head `f4a8620ae`. The record can stay, and the PR can land.
