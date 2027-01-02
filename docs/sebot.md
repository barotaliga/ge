# The standalone bots: `sebot`

The shooter's bots are a program of their own, `sebot`, that joins a server the way a person's
client does: over the network, with a real ping, seeing only what the server sends it. The games
carry no bot code (Quake III Arena's own bots are the one exception, below): a Quake build has
no fighter, no nav and no bot data in it. `sebot` is installed beside the game, and the game
starts it when a player asks for bots.

```
sebot connect 127.0.0.1:27500 --count 4
sebot connect quake.example.org:27500 --count 2 --team red --skill expert --brain shared
sebot train <recordings...>
```

It lives in `bot/` at the top of the tree (GPL-2.0-or-later, `bot/LICENSE.md`), beside `engine/`,
`genres/`, `kits/` and `games/`. Roadmap: [M100](goals/M100.md).

## Why a client, not a seat on the server

- **The same grounds as a person.** A bot seated inside the server reads the match with no delay
  and moves on the server's own frame. A bot on a client has a ping, loses packets, predicts its
  own move and leads its aim by its own latency, as a player does.
- **Any server.** A server needs nothing for it: ours, a dedicated server somewhere else, a
  server running a match mod. A player on that server cannot tell a bot from a person: a name
  from a pool, the same user info and the same protocol extensions asked for as the game's own
  client (`ask_by_switches`), the same answers to the chat's queries (`f_version`, `f_server`:
  `shooters_edge/net/chat_queries.hpp`), nothing on the wire that marks it.
- **The games stay lean.** The bots' code and data (the brain, the nav, the trained nets, the
  map book) are built and shipped with `sebot` alone.

## The tree

| Path | What |
| --- | --- |
| `bot/brain/` | The brain every game's bots share: the fighter, the mind, the nav and the map's nav built from its file, the pilot, the senses, aim, dodge, talk, the trained nets and the where head |
| `bot/squad/` | The squad every game's bots play in (`bot_squad`): the team, its nav and areas off the map file, its picture, its feed, over the seam a game fills (`squad_client.hpp`) |
| `bot/<id>/` | One game's bot module (`q1`, `q2`, `q3`, `rtcw`): its row of the seam (`squad_<id>`), its network client turned into a bot's world (the mirror), its arsenal, its move for the nav |
| `bot/cli/` | The `sebot` program: `connect`, `train`, `status`, the console on stdin |
| `bot/<id>/labs/` | A game's bots' labs: a server and `sebot` in one process on the simulated network, left out with the module |
| `kits/shooterbots/train/` | The offline trainer (Python, run on its own, never in a game) |

`SEBOT_GAMES` (a CMake list, by default every game the build has) picks the modules a `sebot` is
built with. A server whose protocol has no module in the build is refused: `sebot connect`
answers that this `sebot` cannot play that game. `make sebot` builds the program alone: the
engine's libraries it uses, the kits and each module's network client library
(`shooters_edge_<id>_netclient`), and nothing of a game's window, HUD, recordings or server.

A server with a password: `--password-file=<file>`, its first line the password. Bots none of which is on the server any
more (refused, kicked, the server gone) end the program, with an error when none ever got in. `secli bot connect` hands
it the game played and its folder.

`sebot connect <host:port> --game=<id>` plays the game `<id>` (`q1`, `q2`, `q3`, `rtcw`; by default the first
built), on that game's port when the address names none.

## A game's module

The squad names no game. A module fills one row (`SquadGame`, `bot/squad/squad_client.hpp`): its
id and port, the arsenal and map book its bots read, the move its nav is walked with, the content
row the player's packs are opened by, and the call that joins a bot: a `SquadClient` (the network
client, read for its stage, map, level, slot, the prints, the players' names, teams and frags, its
own numbers) and the `SquadMirror` it makes (the bot's world off what that client was sent).

- **QuakeWorld** (`bot/q1/`): teams by the user info's `team`; the move as sent.
- **Quake II** (`bot/q2/`): the client reads into its own recording; the mirror traces the map's
  brushes under Quake II's trace rules with every brush entity of the newest frame where it stands,
  and runs its own player ahead through Quake II's move. The view is sent less the server's turn
  of it, the jump is the up move, a weapon key is `use <weapon>`. A team is a look (`model/skin`):
  a bot whose team names one wears it, any other plays deathmatch and, having no mates, says no
  team line (a Quake II server says a deathmatch's `say_team` to everyone), speaks nothing over
  the squad's voice and shares no brain: the bots of one process are each other's foes. Our server is asked
  for every player's frags, the bot's arsenal and the feel its move runs on; a stock server
  ignores the asks and the bot knows what a stock client knows.

- **Quake III Arena** (`bot/q3/`): the client end runs on the bot's own socket; a move a tick is
  made for the server time the newest snapshot has reached by the bot's clock, its view sent less
  the server's turn of it, the jump as the up move, anything held as the game's "any key" (which
  brings a dead player back), and a weapon key the weapon the next moves name when it is carried.
  The mirror fills the rows the game's own server fills for the bots it seats: the level's brushes
  and curved patches with the snapshot's doors and lifts traced by the game's rules, the items by
  their rows of the game's item table, the shots, the players, and its own player run ahead
  through the game's move. A team game's side is asked for once a level (`team red|blue`); in a
  game without sides the squad's bots are foes. Team lines come in as `tchat`, read as
  `(name): words`; the scoreboard (`score`) is asked for every few seconds for everyone's frags.
  A bot's recording is the game's own (`.dm_68`). Not yet: sounds (the game sends events) and
  another player's weapon. These are the shared bots on a Quake III Arena server; the game's own
  bots are another thing (below).

- **Return to Castle Wolfenstein** (`bot/rtcw/`, GPL-3.0-or-later, so a `sebot` built with it goes
  out under that licence): the client end as in Quake III Arena, joined to a multiplayer match.
  With no team named the bots even the sides out; each side's first is an engineer, then a medic, a
  lieutenant, a second engineer and a soldier, whoever is there counted. **The objectives**
  (`work_rtcw.hpp`) are read off the map's file (the grounds that dynamite opens, the documents and
  where they are wanted, the flags on their poles) and followed through what the client is sent.
  Four times a second a bot picks the job worth most to its side, class and place: dynamite laid,
  armed or disarmed, documents stolen, carried or brought home, a flag taken, a teammate revived,
  its own ground guarded. The brain walks it there as it walks a flag home, and fights on the way;
  at the place the hands take over (the tool out, the view on the spot, the button held). A pane
  or planks in the way are shot, a door is pressed, a lever is worked where a scripted gate holds
  them up, a low opening is stooped under (this game's body stands a head taller than the nav's),
  and two held up in one doorway each take a step another way. A job that gets nowhere for eight
  seconds rests for twenty. A fallen bot waits six seconds for a medic before it asks for the next wave. The
  nav of one of its maps takes a minute or two to build (30 to 40 thousand nodes), and a bot
  stands where it appeared until then. The game's own match bots stay in its module and sit on
  its server.

Nothing under `games/` includes or links `bot/`. `bot/` links the games' network client libraries
and the kits (the dependency runs one way).

## A bot's world

- **What it sees** is what its client is sent: the players in its view, the entities of the
  newest frame, its own stats, the sounds. Its own player is predicted to now through the move
  over the map, as the window's client predicts it. Another player's health, armour or weapons,
  and any entity the server did not send, read as unknown.
- **The map** is read from the player's own packs (`--basedir`) by the name the server sends,
  over the game folder the server names. A missing map comes down the way the game's client
  fetches it. The nav is built from the map file and what the client is sent when it joins:
  every entity's baseline, so each door, plat and button stands where the server spawned it,
  under the server's own entity number. What no client is sent (triggers and teleporters) is read
  off the map's entity text. No rules are run.
- **The clock** is the client's own. Every timer is a difference, so the server's clock is never
  read.

**The map is learned beside the tick.** The nav of a big map takes up to a minute to build, and a
client that sends nothing for that long is dropped. So the program builds it on a thread of its own
(`squad/nav_job.hpp`, `BotTeamConfig::nav_beside`): the bots join, keep their connections alive and
stand until it is ready ("bots: learning <map>"). A map change, a time limit or a stop ends the
build at its next node (`NavSettings::stop`). Labs and tests build it inside the tick, so a run
repeats.

## Brains and talk

One `sebot` process is one squad. Its bots talk to each other in two ways:

- **Voice**: an internal channel between the bots of one process (`bot/brain/voice.hpp`), for
  the same facts a teamsay carries (a foe seen at a place, a place lost or safe, where each one
  goes), with the exact point the speaker means rather than a place name to look up. It is held
  to speech: a line takes 0.25 s to start plus 0.3 s a word, one bot speaks at a time, the same
  words from the same bot are not queued twice, and a line kept waiting over 3 s is dropped. A
  novice in a fight may miss what is said, as with a teamsay. `--voice=0` turns it off.
- **Teamsays**: the lines a team types, sent as `say_team` like a player's bound keys, with no
  gap between them (`--say-gap=<s>` sets one). They are what spectators, recordings and human
  teammates see; a person's teamsay is read by the bots the same way, and so is a squadmate's:
  the keys are quicker than speech, and the voice brings the same news a moment later with its
  exact point.

`--brain own` (the default) gives each bot its own mind: it knows what its client sees and what
it hears. `--brain shared` gives the squad one mind: every foe a bot sees goes into each
squadmate's ears at once, as a sound heard from where that foe is.

Several `sebot` processes may join one server. Bots in different processes share no brain and no
voice: they hear each other through teamsays alone.

## Co-op

`--coop=escort` makes each bot a co-op campaign's companion (`BotTeamConfig::coop`): once the first
player who is not one of its squad is on the map, he is its leader, and the companion's brain
(`bot/brain/companion.hpp`) takes over from the match's: it keeps at his shoulder, takes on
the monsters that come for him, presses the buttons he needs, leaves the exit to him, and every
player is its friend. A map change sets it up afresh and it finds him again. It says no `ready`:
a campaign has no lobby.

`--coop=helper` makes each bot one of a party that works the level instead
(`bot/brain/party.hpp`): it plays the level's way through (keys, buttons, monsters) near the
people, with the heals left to them, out of their way and never into an exit; the squad's helpers
split the map between them, and one stuck where nothing leads out asks for a new start (`kill`).

In the window, `addbot` during Quake's single-player campaign starts such a companion: the game
turns cooperative, its coop door opens on a free port on this computer, and a `sebot --coop=escort`
child joins there (`addbot helper` starts a helper). When the last companion leaves (`removebot`), the game is single player again;
it cannot be saved while one is with you. Quake II's single-player game does the same on its own
port. `coopgame N` and `sv_coop 1` start N companions so once the game runs. Companions are sebot's
alone: without it installed, `addbot` says so, and the games seat none of their own. In a companion's game the nav is built on the campaign's grid from the people's start
(`SquadGame::coop_nav`, `coop_start_class`).

## The maps' charts

A campaign map may have a chart: `bot/<game>/ways/<map>.way`, compiled into the program
(`bot/brain/way_chart`, `way_book`). One stop a line, in the order a player does them:

```
button -828 -1240 104   # shot: lowers the floor to the stairs
key -976 -360 -320      # the gold key
trigger 64 -2284 870
go -1504 -160 168       # a place to pass
exit 1340 1048 568      # to the next map
```

A stop names the plan's own step nearest its point (a `go` gets one of its own). Its first stop not
done comes before what the plan would pick, once a route leads there; the route, the fights and
what is left stay the plan's. A teleporter itself cannot be a `go`: chart the place after it.
Charts are ours: written from the map's entity text and our own runs, never from another bot's
waypoints. The campaign labs take `--ways=<folder>` to try charts from disk and `--ways=off`; a
line that cannot be read is a fault that names it (`tests/bot_way_chart_test.cpp` reads them all).

## The warm-up show

While a server's lobby waits for its match (Quake and Quake II; `SquadClient::lobby_waits`), a bot
with no foe in hand shows off as people do (`bot/brain/warmup.hpp`): it arms itself, runs laps of
the map, hops, flies some hops facing back, takes the map's rocket jumps, and now and then rocket
jumps for the fun of it. It steers the fighter through its `objective` and lets go at once when a
foe comes or the match starts. A campaign's companion and an arena's bots do not do it.
`labs sebot-q1-team --warmup=1` counts the laps and jumps.

## Rocket Arena

On an arena server (one duel at a time out of a line of players, "winner stays, loser goes") the
bots join with no team (`--team ""`, a free for all: a bot's only friend is itself) and keep the
arena's manners, read by `bot/brain/arena.hpp` off the lines every client is told: a count on a
line of its own under a line in the middle of the screen means the bot is in the arena and the
round is about to start, so it takes its place but never fires; "FIGHT!" starts the round, which it
fights as any duel; a round's end ("has failed", "has been defeated", "has won the round", "has
won the match") holds its fire until it is told of the next. A bot told of no round of its own is
in the line: it stands still, presses nothing and watches. The reader names no game, so each
game's module only hands over its client's centre lines (`SquadClient::centres`).

In a round the fighter knows it is in an arena (`Fighter::arena_round`): everyone starts with every
weapon, so it wants no item on the floor and holds no area; the arena's room is all it can reach
from there, which is no pit to climb out of; and with its foe out of sight it walks the room it
stands in (nodes no further than an arena is wide) until they meet.

Getting into an arena is each mod's own, so each game's module walks its door:

- **QuakeWorld's Rocket Arena** seats a player in the line on joining.
- **Rocket Arena 2** (Quake II, `bot/q2/arena_q2.hpp`) draws its menu into the status bar's text,
  one line each, every line but the chosen one in the green characters. A bot walks it with the
  inventory's keys (`invnext`, `invprev`, `invuse`), one key and then a wait for the menu to come
  back changed: the message of the day (`Continue`), `Start New Team`, then the first duel arena
  (`<name> T:<teams>`; a pickup arena only takes its pickup teams).
- **Rocket Arena 3** (Quake III Arena, `bot/q3/arena_q3.hpp`) refuses a client without its client
  version and names the one it wants, so the bot connects again with it; then `start`, and the
  arena and team joins, which the server takes only scrambled with a key it hands each client.
  A bot playing alone goes to a rocket arena (a duel out of a line) and makes a team of its own;
  a bot of a team (`--team`, the default) goes to a clan arena where the map has one (two sides,
  every round to the last one standing) and joins the side with fewer players, so a squad splits
  evenly. Each player's info carries its arena and its side there (the side keyed, but the same
  for everyone on it), and only those on the bot's own side are its friends. A survivor that
  reaches the spot it was searching picks another, so a round ends in a big arena too.

Row M100l.

## Settings: `bot.cfg`

`sebot` reads `bot.cfg` (`--config=<file>`, else `bot.cfg` in the working folder, else in
the game's base folder under `<basedir>`: `id1/`, `baseq2/`): one flag a line, named as on the command line without the dashes (`count 4`,
`skills expert,average`, `traits ...`), and the command line wins over it. A setting has the same
name in the file, on the command line and on `sebot`'s console (`bot2 skill expert`).

## How a game starts bots

- `addbot [N] [novice|average|expert|perfect] [team]` in the game's console, in a Quake or Quake
  II deathmatch (hosted in the window or joined elsewhere, any community QuakeWorld or Quake II
  server included), starts `sebot connect <this server> --count=1 --parent=<the game's process>`
  as a child process, N of them (1 to 16; one bot a child). `removebot` (or `delbot`) ends the
  newest, `removebot all` every one. A bot reads the map from the player's own files, the ones
  the window downloaded from the server included. A game played alone opens a port on the computer's loopback for its bots, so
  nobody else can join it. A child leaves within a second of the game's end however the game ends, and the game
  also stops its children when it quits or switches games. Without the `sebot` program beside the
  game, `addbot` says so and the host page's BOTS row is dimmed.
- The host page's BOTS row starts that many children when the match opens, whether the window
  hosts it or starts a server for it (Quake III Arena's server seats its own bots).
- A dedicated server has no bot setting: its owner runs `sebot` beside it.
- `secli bot connect <server> --count=4 ...` runs the `sebot` beside `secli` with the same words
  and flags; without one it says to build it (`make sebot`).

**Quake III Arena's own bots stay in the game.** Its players expect them: `addbot` in Quake III
Arena, `bot_minplayers` and the classic remix's `cr_bots` keep seating them inside the server,
as before. `sebot`'s q3 module is the shared bots joining a Quake III Arena server as clients.

## Determinism and labs

A lab runs a server and `sebot` in one process over the engine's simulated network
(`engine/net`), on a fixed clock with a set ping, loss and jitter, so a run repeats to the bit
like any other lab. Bots that see with a delay play differently from bots seated in the server,
so the bots' labs' digests are written again once, in the row that moves them.

`sebot-q1-team` (`bot/q1/labs/`) is the first of them: our QuakeWorld server runs the baseline
mod in team play on the fixture halls (or `--basedir` and `--map`), and two sebot teams join it,
red and blue, `--size` a side, as two `sebot` processes would: neither reads the other or the
server. Each side may take its own features (`--red-features`, `--blue-features`), so an A/B of
one behaviour is two runs of one lab.

A test or a lab that wants players moving on a server it hosts itself starts sebot clients beside
it (`bot/squad/beside.hpp`): each side one `sebot` process on the same simulated network, each bot
on its own node with half the ping each way, ticked after every server frame. A side with no team
name is a free for all's players, each bot a process of its own. The server sees players, never
bots: they connect, take a slot, load the map the server names and play. The tests' and
labs' rig (`bot/q1/server_beside.hpp`) hosts our QuakeWorld server with them, on the furnished halls
written to a scratch game folder (`team_halls_folder`, `bot/q1/match.hpp`) in place of the built-in
arena, which a sebot cannot read; `bot/q1/listen_beside.hpp` does the same for the window's own
match.

The benchmarks hold `sebot` against each game's best-known bots, on our server, headless and
faster than real time. `sebot-q3-versus` (`bot/q3/labs/`) seats Quake III Arena's own bots by
`addbot` and joins the sebots over links of a set ping, in a duel, a free for all or team
deathmatch, and counts each side's frags; a sweep over maps, skills and seeds sums its metrics.
`sebot-rtcw-versus` (`bot/rtcw/labs/`) sets a side of sebots against the game's own bots on one of
its maps and counts the objectives blown up, the charges armed and each side's score.
`sebot-q1-versus` (`bot/q1/labs/`) does it for a QuakeWorld mod with bots of its own (Frogbot):
the mod's program on our server, its settings and key presses given as flags, one duel a run.
When sebot loses a benchmark, why the other bot plays that part better is found out and its
behaviour built into `bot/`, never its code. Where the other bot's licence is not one this tree's
tier can take, a reader in a separate session writes the behaviour down and the implementer works
from that alone (the `clean-room` skill).

## Training

The rows read off recordings, the trainer, the trained nets and the where head move with the
brain: `sebot train` is the front door.

### Trained nets

`net <file.genet>` (`--net`) names a trained net every bot moves with along its routes, as the
people it was trained on move; `where <file.genet>` (`--where`) names the where head a bot claims
its key area with past the match's opening (`bot/brain/nets.hpp`). A path not found as given is
read under the game's folder (`<basedir>/id1/nets/dm.genet` for `nets/dm.genet`). A file that does
not read, is damaged or was trained on another view leaves the bots on their own pilot or rules,
and `sebot` says why as it starts. QuakeWorld's bots play with the where head that ships in the repository
(`kits/shooterbots/nets/where.genet`, compiled in) when `--where` names none, unless the game's
folder holds a server's own (`<basedir>/<game>/nets/where.genet`, grown by `sv_botnets` from the
matches it records, or by `secli bots refine`); `--where=off` leaves them on their own rules.
