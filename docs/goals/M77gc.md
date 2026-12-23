Status: done
Milestone: **The server list players see takes a game's own filters, and can ask a server a second question**: what M77eq gave the engine's page, on Shooter's Edge's JOIN A GAME too
Exit: a game module hands its filters in beside its server query and JOIN A GAME steps, says and counts them, a game that hands none in unchanged; a server list may ask each server a second question whose words join the first answer's; the third generation's kit has its own; held by tests
Labs: none (`tests/browser_game_filter_test.cpp`, `tests/net_server_list_test.cpp`, `tests/shooters_edge_servers_page_test.cpp`, `tests/gen3_server_list_test.cpp`)
Priority: 60

Asked for by M77dj: no game's list page is the engine's own yet.

The engine's half (MPL, built 2026-12-23 by a session that had read no GPL source):

- `FilterSet` (`engine/browser/game_filter.hpp`): the filters, the choice in force, its words, its
  step, and `drop_hidden` for the rows. The engine's page runs on it.
- `net::ServerQuery::more` and `read_more` (`engine/net/server_list.hpp`; `docs/networking.md` § A
  game's own servers): the second question, none by default.

JOIN A GAME (GPL-2.0-or-later, built 2026-12-23 by a session that had read no GPL-3.0 source):

- `ServersPage::set_filters` (`games/shooters_edge/menu/servers_page.*`): the page's `FilterSet`; the
  keys 1 to 9 (which the window now hands the menu, `menu_press 1` too), the words, the hidden count,
  `filters()` and `filter_words(int)`, and `ServersPress::filter` with `ServersButton::filter`.
- `ServerAsks::filters` (`games/shooters_edge/net/server_asks.hpp`), null by default; `browse_for`
  hands them to the page and takes the last game's away. No game hands any in yet.

The kit's second question (GPL-2.0-or-later, the same session):

- `ListedGame::asks_info` (`kits/gen3/server_list.hpp`), false by default: with it, `listed_query`
  fills `more` and `read_more` with the short info request and `read_listed_info`. No game asks yet.
