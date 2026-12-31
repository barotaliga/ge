# menu-server-browser-page: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2610, branch `claude/project-thread-ua1ez5`, read read-only at head `0ee254bdd`.
Method: each file of ours (the six files of `engine/serverlist` and its test) was read side by side
with every file the reference read covers. `node tools/similarity.mjs compare` was run blind for
every pair, and also against the reference's two menu tests, which the implementer had seen some
of (below).

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/serverlist/server_browser.hpp` | no resemblance | 0 fail. Its public readers kept three reference names at the first head (`dcf5883e8`); they are renamed. |
| `engine/serverlist/browser_state.hpp` | no resemblance | 0 fail. The web listing's type and two helpers kept reference names at the first head; they are renamed. |
| `engine/serverlist/browser_list.cpp` | no resemblance | 0 fail. The warns are struct 0.39 or below, with names 0.15 or below. |
| `engine/serverlist/browser_rows.cpp` | no resemblance | 0 fail. At the first head, the found order warned at 0.45. It is now a sort followed by a stable partition, and the cut is a prefix search; both are below 0.40. |
| `engine/serverlist/browser_draw.cpp` | no resemblance | 0 fail. The highest warn is the cell text (struct 0.45, names 0, skeleton 0.13): a short format of one field, in its own split. At the first head, the entry under the cursor warned at 0.53; it was reshaped and is now below 0.40. |
| `engine/serverlist/browser_settings.cpp` | no resemblance | 0 fail, 0 warn. |
| `tests/serverlist_server_browser_test.cpp` | no resemblance | 0 fail. At the first head, two tests (the settings and commands, the sort codes) failed against the reference's page test (struct 0.55 and 0.42), and four more warned. All were rewritten one fact per test, with fixtures of their own. One small helper (the names of a listing) warns at 0.51 against the reference's list file, with names 0.28. |

Disclosures from the implementer, checked here:
- An earlier text search printed a few lines of the reference's page test. At the first head, the
  test of ours resembled it. The rewrite was compared against both reference menu tests by path,
  and it passes with no warns.

Verdict: no resemblance at head `0ee254bdd`. The record can be kept, and the PR can land.
