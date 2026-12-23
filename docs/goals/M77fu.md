Status: open
Milestone: **Return to Castle Wolfenstein's match on the shared order rules and match log**: its idle, talk, lives and side caps, its log, named places, held flags and script steps use the shared pieces every classic game can use
Exit: `rtcw/server/rtcw_match_gate`, `rtcw_match_talk`, `rtcw_match_log`, `rtcw_match_where` and `rtcw_match_flags` keep only the game's own words, numbers and settings' names, and the shared rules do the rest; `se-rtcw-match` and the match's tests unchanged
Labs: `se-rtcw-match` (unchanged)

The game's directory is GPL-3.0-or-later and may link every shared piece, so this is a session that
works on that game. The order rules are in `engine/server` (M77ds: `docs/servers.md` § Keeping
order); the log, places, held flags and script steps come with M77dt. A behaviour the shared piece
lacks is added there as a choice that is off for the other games.
