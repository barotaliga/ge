Status: open
Milestone: **The server list players see takes a game's own filters, and can ask a server a second question**: what M77eq gave the engine's page, on Shooter's Edge's JOIN A GAME too
Exit: a game module hands its filters in beside its server query and JOIN A GAME steps, says and counts them, a game that hands none in unchanged; a server list may ask each server a second question whose words join the first answer's; the third generation's kit has its own; held by tests
Labs: none (`tests/browser_game_filter_test.cpp`, `tests/net_server_list_test.cpp`)
Priority: 60

Asked for by M77dj: no game's list page is the engine's own yet.

The engine's half (MPL, built 2026-12-23 by a session that had read no GPL source):

- `FilterSet` (`engine/browser/game_filter.hpp`): the filters, the choice in force, its words, its
  step, and `drop_hidden` for the rows. The engine's page runs on it.
- `net::ServerQuery::more` and `read_more` (`engine/net/server_list.hpp`; `docs/networking.md` § A
  game's own servers): the second question, none by default.

Left, both for a session that writes GPL-2.0-or-later code and reads no GPL-3.0 source:

1. `games/shooters_edge/menu/servers_page.*` holds a `FilterSet`; the module's server asks get an
   optional function that returns the filters (none by default); the keys 1 to 9, the words, the
   hidden count, readers, and a press with an index for a game that draws the page by itself.
2. `kits/gen3/server_list`: the kit's second question, its short info request, for a game that asks for it.
