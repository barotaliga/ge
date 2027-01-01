# Online services: accounts, logins, the master and browser, the hub, lobbies, matchmaking

What surrounds a match for every classic game alike: one account across every game, logins on
servers, the server list from masters and the LAN, hosting from inside the window, the hub's
website of live games and demos, the lobby, ranked play, presence and invites. All of it is the
engine's; a game brings only its protocol's few lines.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/account/` (`store.hpp`, `service.hpp`, `ticket.hpp`, `names.hpp`, `matches.hpp`, `ladder.hpp`, `matchmaker.hpp`, `friends.hpp`, `client_login.hpp`, `client_presence.hpp`) | One account across every game, names reserved by a key folded per game, tickets checked offline by a server, one-time login codes, match reports, ladders, the matchmaker, friends and invites (`docs/accounts.md`) |
| Engine | `engine/server/login.hpp`, `accounts.hpp` | Logins on a game server: the console line, its own service or its master |
| Engine | `engine/net/master.hpp`, `server_list.hpp`, `directory.hpp`, `discovery.hpp`, `status.hpp` | The master (servers, TV nodes, forwarders beat to it), the server list, LAN discovery, a node's status record |
| Engine | `engine/net/hosting.hpp`, `reach.hpp`, `rendezvous.hpp`, `portmap.hpp` | Hosting from inside a game, NAT traversal, opening a port on the router |
| Engine | `engine/net/session.hpp`, `engine/server/match.hpp`, `listen_console.hpp` | The lobby: seats, teams, ready, warmup, the countdown |
| Engine | `engine/net/report.hpp` | A finished match's report with the game's own columns |
| Engine | `engine/hub/` (`spec.hpp`, `poller.hpp`, `api.hpp`, `pages.hpp`, `watch.hpp`, `radar.hpp`, `archive.hpp`) | The hub: a game's `HubSpec`, the poller, the JSON API, the pages, the archive by hash, watching in a browser (`docs/hub.md`) |
| Engine | `engine/web/`, `engine/webtransport/` | A game's viewer in the browser; WebTransport sessions |
| Engine | `engine/hops/forward/`, `engine/hops/proxy/` | Forward and proxy hops (`docs/tv.md`) |
| Engine | `engine/services/` | Platform stores: achievements, stats, cloud, presence, Discord (`docs/services.md`) |
| Shell | `games/shooters_edge/games/q1/net/qw_browse.hpp`, `menu/servers_page.hpp` | The classic status query and master list feeding the engine's list; the engine's browser page (`engine/serverlist`) in the games' letters |
| Shell | `games/shooters_edge/client/listen/listen.hpp`, `lobby_room.hpp`, `lobby_console.hpp`, `host_dedicated.hpp` | The listen server, its lobby, a dedicated server started from the host page |
| Shell | `games/shooters_edge/hub/`, `web/` | The game's hub binary with its modes and words; the web viewer |

## Each game's

| | Quake | Quake II | Next |
| --- | --- | --- | --- |
| Login | `games/q1/net/qw_login.hpp` (`*auth`, the line taken) | `games/q2/net/q2_login.hpp` (its key tag in a message of its own, `account-key` bit) | its login lines |
| Browse | the classic status query | its status query | its query |
| Match report | `net/tally.hpp`, `qw_stats.hpp` | from its rules' tally | its tally |

## Adding a game

1. JOIN A GAME: its status query and what its servers' answers mean (§ The server browser, below).
2. Its login: the server says its key tag only to a client that asked (an extension bit); our window
   trades its ticket for a one-time code and sends the login line. A stock server never says a tag,
   so nothing is tried there.
3. Its match report's columns.
4. Its `HubSpec` (modes, words), its live map and radar for the hub.
5. **Its own look on the hub** (`docs/hub.md` § A look per game). Every game keeps its own; none
   borrows another's. In the game's row of the hub's stills: `game_of` names the game for every
   record its servers send, community servers' included; `skin` gives its letters, its console's
   picture, a tile and its colours from its packs; `render` draws a map from the camera its match
   ends on, aimed at the camera's target when it has one, else from a spawn; `board` lays its
   scoreboard over that picture as the game does (§ The scores on a card there). In
   Shooter's Edge that is `GameAdapter::hub_board` (`games/shooters_edge/client/hud/hub_board.hpp`): the
   game's own scoreboard code run on the server's record, never a second layout, and what a record
   does not tell left out with its heading. Have the game's `fill_status` tell the sides, minutes
   and team scores its board shows. Nothing from a pack
   is committed. In Shooter's Edge the look is one row of `kHubLooks`
   (`games/shooters_edge/hub/looks.hpp`), file names and colours. Check it with a front page holding
   a match of each game, and the game's own tab.

## The server browser

The browser is the engine's (`engine/serverlist`, docs/networking.md § The server browser page): the
list kept on disk and shown at once, the masters asked no more often than their answers age, the
search, the saved filters, favourites, recent servers and friends, waiting for a place, the routes.
The page over the whole window is the shell's (`menu/servers_page.hpp`, `menu/servers_letters.hpp`).
A game writes none of that. It hands over:

| What | Where | Left out |
| --- | --- | --- |
| Its status query and its answer read into a `ServerInfo`; its master's; its LAN ports | `ServerAsks::query`, `lan_first`, `lan_last`, `master_port` | its servers are not listed |
| In that `ServerInfo`: the people apart from the bots (`ServerPlayer::bot`, or `bots` when only a number is known), colours, minutes, sides' scores, time left, the state in words, every setting it says (`keys`) | the same reader | a list without that column; nothing is guessed |
| Its id, one a game | the module's `id`: the file its servers are kept in and its name on a hub (`net/game_browse.cpp`) | its servers would share a file |
| A server's or a player's name as plain text, for the search and the command line | `ServerAsks::plain` | the classic letters are read: a game with its own colour marks (`^1`) keeps them in the name |
| Whether a match can be watched by joining it | `ServerAsks::watchable` | T says it can't be watched; else it joins as a spectator (`observe <address>`, which is `connect` with the join's `spectator` set: the game's join sends it its own way) |
| Whether an answer its reader takes is one of its own servers', when another game answers in the same form | `ServerAsks::plays` (`yes`, `no`, `maybe` by the protocol number, say) | the loaded game is taken to be it, else the first that reads it |
| The port that tells its servers when they answer no status question | `ServerAsks::silent_port` | joining one from another game doesn't open this one |
| The words it puts on a list and its own marks (a mode picture, a fair-play tag) | `ServerAsks::filters` | the shared filters alone |
| Its letters and pictures: the title, the buttons, the map's picture | `OwnLook::servers` (a `ServersSheet`) | the engine's letters |
| SPACE, the server over its map: its own scoreboard, the same one its hub cards draw | `GameAdapter::hub_board`, with `sheet` naming the letters' picture; `OwnLook::server_preview` for a page of its own | the players in plain rows |

**The keys told at a page's foot** are a word or two each: the key, then what it does ("enter join",
"t spectate", "space back"). The shared sheet (`menu/letter_sheet.hpp`) writes the key in the value's
ink, white in the classic looks, and the rest in the label's, so a game's letters fill both inks. In
the look at a server UP and DOWN pick a player, LEFT and RIGHT go to the next server, SPACE goes back.

Everything a server says is searched without more work: a word is looked for in its name, map,
mode, mod, players and settings, and `key:value` and `ping:<60` narrow it. So put a thing players
search for into the answer's own field, not into a caption. A mod is a field too (`game`): "only
this mod" is a saved filter, never a page of the mod's own.

**Tell bots from people from what the answer says.** A bot the server plays itself has no ping; a
bot that joined as a client (`sebot`) says so in its info. A game whose answer cannot tell them
apart leaves them counted as people.

**Joining opens the server's game, and a new game gets it from its status query alone.** Every join
asks the server each game's question (`net/join_game.hpp`), and the game that reads the answer is
opened first when another is loaded. So the reader refuses what is not its own form, `plays` settles
a form two games share, and our servers of the game say its id in the `*game` key.
`tests/shooters_edge_join_game_test.cpp` gets the new game's answer as a row.

**A look gives back the boxes it drew.** One of them is the search line's (`Press::find`), or UP
from the first row does not reach it. The page's letters come from its own key list
(`client/window/main_menu.cpp`), none of them W, A, S, D or R, which move in every menu.

**Be a good guest.** Trials and tests list servers on the simulated network. A server of ours
started for a trial must not announce itself: point its masters at nothing.

Check it with `se-browser` (every page state) and the game's own list lab, and look at the page
once with the game's packs.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Accounts and stats across servers | Quake's community services | `engine/account` |
| Masters and server browsers | both games' communities | `engine/net`, each game's query |
| A website of every live game and demo | Quake's community sites | `engine/hub` |
| Ranked ladders and matchmaking | ours | `engine/account` |

| Drawback left behind | How |
| --- | --- |
| A name anyone can take on any server | names reserved per account, folded per game |
| A password typed to each server | a ticket checked offline, one-time codes |

## Labs and tests

`se-login`, `se-browser`, `se-hub`, `match-report`, `hub-viewer`, `net-session`, `net-reach`.
