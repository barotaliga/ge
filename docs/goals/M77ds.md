Status: done
Milestone: **A server that keeps order by itself, for every game**: the idle warned and removed, a limit on how fast one player talks and calls out, lives that leaving does not give back, and caps for each side, as features of the server core
Exit: the four as features on `engine/server`'s seam, each one setting, off or at today's value by default; Return to Castle Wolfenstein's dedicated server moves onto them in M77fu; the other classic servers get the idle and the talking ones
Labs: `se-rtcw-match` (unchanged) and the server core's own trial

What each does, in plain words.

- **The idle**: a player who has pressed and turned nothing for a set time is warned once some
  seconds before, then removed, or made a watcher where the game has those.
- **Talk**: every line a player sends adds to a debt that falls with time; past a limit the next lines
  are refused and the player alone is told. A game gives each kind of line its price.
- **Lives**: a number for each player or for each side, counted for a round. Who leaves and returns in
  the same round comes back with what was left, known by address or by account.
- **Caps**: how many play at once and how many on each side; who comes after watches, is told why, and
  a side too far ahead in number takes nobody.

**Where it is.** `engine/server/idle.hpp`, `talk_debt.hpp`, `lives.hpp` and `play_caps.hpp` are the
rules, `order.hpp` the features on the seam, `docs/servers.md` § Keeping order the settings. All are
off until set, and a game registers only the ones it wants. Quake, QuakeWorld and Quake II take
`sv_idlekick_time` (a plain number does what it did) and `sv_talkdebt`; Quake III Arena takes
`sv_talkdebt` with a voice line at two seconds, and keeps its own `g_inactivity`. Lives and caps
are offered to no older game. The trial is `engine/server/order_trial.hpp`, in the `server-core` lab.
