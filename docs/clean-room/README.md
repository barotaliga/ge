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

| Topic | For | Implemented in |
| --- | --- | --- |
| `scoreboard-model/` | the engine's scoreboard model (M106h3) | audited: no resemblance (PR 2557) |
| `menu-settings-rows/` | the engine's settings rows for menu pages (M106h1) | audited: no resemblance (PR 2561) |
| `menu-config-controls/` | the engine's configuration and controls pages (M106h1) | audited: no resemblance (PR 2569) |
| `menu-screenshots-page/` | the engine's screenshots page (M106h1) | audited: no resemblance (PR 2583) |
| `menu-recordings-page/` | the engine's recordings page (M106h1) | audited: no resemblance (PR 2597) |
| `menu-server-browser-page/` | the engine's server browser page (M106h1) | audited: no resemblance (PR 2610) |
| `letter-kit/` | the engine's letter kit for menu words (M106h2) | audited: no resemblance (PR 2616) |
| `replay-keys-overlay/` | the engine's pressed-keys overlay for replays (M106h4) | audited: no resemblance (PR 2621) |
| `replay-player-table/` | the engine's replay player table (M106h4) | audited: no resemblance (PR 2623) |
| `replay-player-face/` | the engine's replay player face (M106h4) | audited: no resemblance (PR 2627) |
| `replay-between-frames/` | the engine's replay between frames (M106h4) | audited: no resemblance (PR 2631) |
| `replay-export-clock/` | the engine's replay export clock (M106h4) | audited: no resemblance (PR 2633) |
| `tv-growing-recording/` | the engine's growing recording for TV (M106h5) | audited: no resemblance (PR 2635) |
| `tv-playlist-viewer/` | the engine's TV playlist viewer (M106h5) | audited: no resemblance (PR 2637) |
| `tv-playlist-node/` | the engine's TV playlist node (M106h5) | audited: no resemblance (PR 2643) |
| `tv-demo-sources/` | the engine's TV demo sources (M106h5) | audited: no resemblance (PR 2640) |
| `console-game-layers/` | the engine's console game layers (M106h6) | audited: no resemblance (PR 2634) |
| `cvar-lift-classic-settings/` | classic-layer settings lifted into the engine: chat lines, msg_filter, chat HUD, mouse grab, sound extras, demo clock and keys, console log, Tab listing (M119f) | audited: two function names resembled, renamed (PR 2840) |
| `console-text-markup/` | the console's text markup: glyph escapes and colour codes (M21k) | audited: the escape table's order resembled, reordered by cell |
| `gen3-bsp47-aas8-recordings/` | the gen3 kit reading version 47 maps, version 8 bot maps and route caches, and later recordings (M77b) | audited: no resemblance in the new lines; two older kit lines match the GPL-2.0 source they were written from |
| `shooter-flame-stream/` | the shooter module's thrown fire and whom it reaches (M77ej) | audited: no resemblance |
| `shooterbots-way-finding/` | the way search any shooter's bots use (M77df, M77dl) | audited: no resemblance after four comments were reworded |
| `thrown-fire-and-bolts/` | how thrown fire and seeking lightning look, in the engine (M77cx) | audited: comment wording in two headers and one function's name resembled, reworded and renamed; no resemblance since |
| `lamp-glows/` | the engine's lamp glows and what hides them (M77cw) | audited: one test resembled, rewritten; no resemblance |
| `match-bot-tricks/` | walls, throws, blasts and goals of any shooter's bots (M77do, M77dp, M77dq) | audited: five functions and names and comments of the first round resembled, rewritten and renamed; no resemblance since |
| `thinning-shades-ripples/` | pieces that thin out, soft shades under bodies and rings round a wader, in the engine (M77cy) | audited: comment wording in two headers and a test resembled, reworded; no code resembled |
| `campaign-player/` | the bot that plays any shooter's single-player levels, and its runner (M77dg, M77dm) | audited: seven comments resembled in part, reworded; no code resembled |
| `level-runner/` | the engine's level played with saves, built from answers 5 and 20 to 31 of `campaign-player/` (M77dh) | audited: the wording of three comments, a header and a printed text resembled, reworded; no resemblance since |
| `campaign-habits/` | fifteen habits of that bot: what failed tried another way, cover, closing in, loading, when not to save (M77gp) | audited: the wording of four remarks and a name resembled, changed; no resemblance since |
| `work-beside-a-game/` | long work on threads of its own beside a running game, its share and giving it up, in the engine (M77ee) | audited: two comments, two names and two test counts to change, changed; no resemblance otherwise |
| `demo-statistics/` | the demo metadata standard's statistics (M164) and the engine's reader of them (M165) | the text and its schema, `docs/demo-metadata/`; the engine's code (`engine/replay/metadata*`) only carries the standard's members and counts nothing, and the similarity audit passes |
| `fm-song-and-effects/` | how Doom's songs play on an FM card, how that chip sounds, and its sound effects, for the engine's music player and sound rules (M61e, M61ak) | the songs: `engine/audio/song`, `fm`, `fm_bank`, `fm_driver`, `fm_song`, audited: no resemblance (M61e); the sound effects not yet |
