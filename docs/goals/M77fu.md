Status: done
Milestone: **Return to Castle Wolfenstein's match on the shared order rules and match log**: its idle, talk, lives and side caps, its log, named places, held flags and script steps use the shared pieces every classic game can use
Exit: `games/rtcw/server/rtcw_match_gate`, `rtcw_match_talk`, `rtcw_match_log`, `rtcw_match_where` and `rtcw_match_flags` keep only the game's own words, numbers and settings' names, and the shared rules do the rest; `se-rtcw-match` and the match's tests unchanged
Labs: `se-rtcw-match` (unchanged)

The game's directory is GPL-3.0-or-later and links every shared piece. Nothing had to be added to
them; the order rules are in `engine/server` (M77ds: `docs/servers.md` § Keeping order), the log,
places, held flags and script steps where M77dt put them. What the match gives each of them:

- **The idle** (`idle_check`): `g_inactivity` as the limit, the warning ten seconds before, its own
  words. Here a key held down is something done, so the game marks the player active itself.
- **Voice lines** (`talk_say`): the limit is thirty seconds owed and one call, a call's price
  34 seconds shared by `g_voiceChatsAllowed`. Typed lines cost nothing.
- **Lives** (`LivesBook`): the round's lives are one visit, by the id a client sends, and who has had
  it is refused until the next round. The bodies left of them stay in the player's own state, since
  that is what its client shows.
- **Caps** (`caps_refuse`): `g_maxGameClients` for the match and the even sides as a lead of one.
- **The ban list** (`ban_refuses`): the operator's one text is read into the server's list.
- **The log** (`classic/match_log.hpp`), **places** (`nearest_place`, `placed_name`,
  `side_list_due`), **flags taken by hand** (`held_press`) and **script steps** (`script_run`'s
  listener).

Three small things differ from before, all on the server's own side:

- A new `g_inactivity` counts at once for who is idle already; it counted from their next move.
- One who was idle before the setting was turned on has the whole of the new time, not a minute.
- A script's step that waits is printed once under `g_scriptDebug`; one begun by an event was
  printed again by the same frame's run.
