# Shooter's Edge

Play the classic shooters you own in one modern program: **Quake, QuakeWorld, Quake II, Quake III
Arena and Return to Castle Wolfenstein**, with their mission packs, on macOS, Linux and Windows.

You need your own copy of each game, from a shop or an old disc; Quake's first episode is free. Shooter's
Edge is not made or endorsed by id Software. It is built on [gameengine2](../../README.md).

- [What it can do](#what-it-can-do)
- [Install and play](#install-and-play)
- [`secli`, the game from a terminal](#secli-the-game-from-a-terminal)
- [The agent skill](#the-agent-skill): an AI agent that hosts, sets up and films for you
- [Host a server](#host-a-server), [host a hub](#host-a-hub), [make a film](#make-a-film)
- [Read more](#read-more)

## What it can do

**Play them as they were, or better**

- **One quality setting**, 0 to 10: 0 is the original picture, pixel for pixel, in its software or GL look; higher brings live
  light and shadows, reflections, real skies, water, lava and smoke.
- **Classic enhance** makes sharper textures with relief, cleaner sound and smoother models from your own copy, on your
  machine. Your own texture packs work in every game.
- **Ragdolls, blood and gore**, each a switch.
- **The campaigns**, the mission packs (Scourge of Armagon, Dissolution of Eternity, The Reckoning, Ground Zero, Team Arena) and
  mods made for the original games.
- **One modern menu** with search, or each game's own.

**Remix: mix the games**

- Weapons, items, monsters, players, physics, sounds, the HUD, the announcer and the maps of one game in another. Each is
  a setting (`cr_weapons`, `cr_monsters`, `cr_player` and others), or a row on the REMIX pages.

**Play with others**

- **Original servers and original players**: join the servers people run today, and let original clients join yours.
- **One server browser** for every game: search by player, map, mod or mode as you type.
- **Bots** for every game, as `sebot`: they join any server as players do, at the skill you pick.
- **Maps you lack** are fetched, and an account keeps your name and results.

**Watch, record and film**

- **Recordings** of every match, in our own format and the games' own: rewind, slow motion, anyone's eyes, a live map from
  above, the keys each player pressed. Several recordings of one match play as one.
- **The movie maker**: films as text files, staged with the games' figures or cut from recordings.
- **Video** saved from any recording, ready for a video site.

**Host**

| Program | What it is |
| --- | --- |
| `sesv` | The server, for every game |
| `setv` | TV: a crowd watches one match, with a delay, and takes no places on the server |
| `seproxy` | A steadier game over a bad line |
| `sefwd` | A forwarder: a better route to a far server, and the way in for browsers |
| `sehub` | The hub: a community's website with live matches, recordings and the game playing in the page |

**From a terminal, and by agents**

- **`secli`** does without a window what the menus do, with answers a program can read.
- **The agent skill** teaches an AI agent all of it with one command.

## Install and play

There is no ready-made download of the game yet, so it is built on your machine, with three
commands. The first build downloads what it needs and takes long: up to two hours on a machine with
four cores, less on a faster one. Later ones only build what changed. It needs about 4 GB of memory and 15 GB of disk.

```sh
git clone https://github.com/barotaliga/ge.git && cd ge
make setup                  # once per machine: the compiler, CMake and the other tools
make run:shooters_edge      # builds the game and opens it
```

Then **SELECT GAME ▸ ADD GAME** finds the games on your disk, checks the files and adds them. The same
from a terminal: `secli games find` and `secli games add <folder> --yes` ([below](#secli-the-game-from-a-terminal)).

- **macOS:** the first `git` asks to install Apple's Command Line Tools: accept, then go on.
- **Linux:** Ubuntu 24.04 and 22.04. On another distribution, install what
  [`tools/setup-ubuntu.sh`](../../tools/setup-ubuntu.sh) lists.
- **Windows 10 and 11:** there is no `make` yet on a new machine, so the first command is
  `powershell -ExecutionPolicy Bypass -File tools\setup-windows.ps1`. After it, run `make` from Git Bash
  inside "x64 Native Tools Command Prompt for VS".

Open a new terminal after `make setup`, so that it finds the new tools.

| Command | What it does |
| --- | --- |
| `make run:shooters_edge` | Every game in one window, with SELECT GAME |
| `make quake`, `make quake2`, `make quake3`, `make rtcw` | One game alone, as its own program; quicker to build |
| `make quake3 ARGS="+map q3dm17"` | `ARGS` goes to the game: a map, a setting, a server to join |
| `make install` | All of them as commands: `se`, `quake`, `quake2`, `quake3`, `rtcw`, and the terminal's `secli`, `ge` and `sebot` |
| `make install:shooters_edge` | Only `se` |
| `git pull && make install` | Update |
| `make clean` | Removes old build files. Settings, saves and recordings stay |
| `make help` | Every command |

`make install` puts the commands in `~/.local/bin` (`INSTALL_DIR=<folder>` for another place) and says so if
that folder is not on your `PATH`. They run what was built in this folder, so keep it.

**On a Mac, does the view stop for a moment at each click?** A program that snaps windows into place, such
as Magnet, looks at every click before the game gets it. Quit it while you play.

## `secli`, the game from a terminal

`secli` does without a window what the game does in its menus, for people and for agents: find and add
games, read and change settings, list and join servers, host, search and download recordings, check films.

```sh
make install:cli                       # builds and installs secli, ge and sebot
secli help                             # every command; secli help <command> for one
secli games find ~/Games               # which games are there, and is every file whole?
secli games add ~/Games --yes          # copy them to where the game looks
secli servers --fs_basegame=q1         # Quake's public servers and who plays
secli join <address>                   # open the game and join
secli settings search crosshair        # find a setting, with what it does
secli path                             # where the settings, games and recordings lie
```

`--json` after any command gives the answer as one object. `--fs_basegame=` says which game is meant: `q1`
(Quake and QuakeWorld), `q2`, `q3` or `rtcw`. More: [docs/gamecli.md](../../docs/gamecli.md).

## The agent skill

An AI agent can do all of this for a player: set up a server, build a config, find a recording, make
a film. `secli` carries the instructions, for the version it was built with, and installs them where
agents look:

```sh
secli install-skills                   # in this folder (.agents/skills and .claude/skills)
secli install-skills --global          # for every folder of this user
secli install-skills --path=<folder>   # somewhere else
```

That writes one skill, `shooters-edge`, with a topic for each thing a player asks for; the agent opens
the one it needs. Then ask in your own words: *"help me host a Quake II server for my friends"*, *"make a
film of our last match"*. After an update, run it again.

The topics can also be read here, with nothing installed:

| To | Read |
| --- | --- |
| Host servers, TV, a forwarder or a hub | [`hosting.md`](cli/skills/hosting/hosting.md) and the files beside it |
| Find and add games | [`games.md`](cli/skills/games/games.md) |
| Make a film | [`movie`](../../consumer-skills/movie/SKILL.md) |
| Set up controls, looks and server settings | [`player-config`](../../consumer-skills/player-config/SKILL.md) |
| Find, download and watch recordings | [`demos.md`](cli/skills/demos/demos.md) |

## Host a server

On a server without a screen the same three steps apply: clone, `make setup`, then build only what a
server needs.

```sh
make install:cli install:server                       # secli and sesv
secli games add <folder with the games> --yes         # the server needs the game's files too
secli host --dedicated --fs_basegame=q1 --map=dm4     # start a server; it runs on when the terminal closes
secli server info 127.0.0.1:27500 --fs_basegame=q1    # it answers, with its name, map and players
secli host list                                       # what runs; secli host stop 27500 ends it
```

| Game | `--fs_basegame=` | Port (UDP) |
| --- | --- | --- |
| Quake, QuakeWorld | `q1` | 27500 |
| Quake II | `q2` | 27910 |
| Quake III Arena, Team Arena | `q3` | 27960 |
| Return to Castle Wolfenstein | `rtcw` | 27960 (`--port=27961` beside Quake III) |

Settings are in each game's `server.cfg`; `secli server settings --fs_basegame=q1` says where it is and what
each setting ends as. No server is listed publicly until you ask for it, except
Quake III Arena's: it tells three public lists that it is up, as the original did. For a private one put
`sv_master1 none`, `sv_master2 none` and `sv_master3 none` in its `server.cfg`. A server on the internet needs its
port opened in the router or the firewall, and `secli service add` keeps it running after a restart:
[the hosting topic](cli/skills/hosting/hosting.md) goes through it all, and
[docs/servers.md](../../docs/servers.md) describes the server itself.

**Ready for a competition.** `secli host templates` lists what there is for each game and mode, and
`secli host new ktx-4on4 --name="Ann's league" --map=dm3` writes the config and prints the line that starts the server.

**Started only when somebody plays.** One small program can hold a port for each game, answer the server lists, and start
a server when the first player joins; it ends the server a minute after the last one has left. You set the most servers, processor and
memory it may use. Quake, QuakeWorld, Quake II and Quake III work this way:

```sh
secli scale init          # writes scaling.cfg, with every setting explained, and says where it is
secli scale check         # what would run, on which ports, and what is wrong
sesv --scale              # run it; secli scale shows what runs now
```

[Servers on demand](cli/skills/hosting/hosting-on-demand.md) has the rest.

An idle server is cheap: servers for all the games waiting on one machine take about 2% of one
processor core and 175 MB of memory together.

## Host a hub

A hub is a website for a community: every server with its scoreboard as it changes, live matches and
recordings that play in the page, and an archive of recordings. It is one program, `sehub`, and one
folder with its settings in `hub.cfg`.

```sh
make run:hub                # the hub on this machine, http://localhost:28080/: it finds the servers that run here
make run:hub HUB_WEB=0      # the same without the player in the page, much quicker to build
make install:hub            # the sehub command, for a hub that stays
make build:web              # the player that draws matches in the page; as long as a first build again
```

Around it, each a program of its own and each optional:

| Program | Installed by | What it is for |
| --- | --- | --- |
| `sesv` | `make install:server` | The game server |
| `setv` | `make install:tv` | TV: many watch one match, with a delay, without taking its places |
| `sefwd` | `make install:forward` | A way in for players with a bad route, and for browsers |
| `seproxy` | `make install:proxy` | A steadier connection over a bad line |

`sesv --scale` (above) starts a hub by itself, so the page lists each game with its Join link while no server runs, and it
can run a TV of the hub's recordings beside it (`scale_demo_tv_port`).

[Setting up a hub](cli/skills/hosting/hosting-hub.md) has the files, the ports, what a hub
sends to visitors and how to put it on the internet; [docs/hub.md](../../docs/hub.md) has the design.

## Make a film

A film is a text file, `night.ges`, in the game's `movies` folder: scenes, actors, cameras, words, music and titles,
staged with a game's own figures or cut from recordings. The game plays it, and saves it as a video. This is a whole one:

```ges
movie "Night watch"
game quake
map start
mark here 470 640 -40 facing 0
mark there 640 640 -40 facing 180
actor ranger figure player holds shotgun at here
actor ogre figure ogre at there
camera two at 555 470 14 looks at ranger and ogre lens 24
camera close at 540 614 -22 looks at ranger lens 65

scene "The hall"
  cut to two
  two pushes in 25 over 4
  ranger says "How long have you been standing here?"
  ogre says "Since 1996."
  cut to close
  ranger says "I brought you something."

page "The end"
  title "The end" for 2
```

```sh
make install:cli install:shooters_edge # once; then add the game: secli games add <folder> --yes
secli path --fs_basegame=q1            # shows the movies folder a Quake film goes in
secli movie guide                      # every word of the language, and how to work
secli movie check night.ges            # what does not read, by line
se +set fs_basegame q1                 # then in its console: movie_play night, movie_save night
```

On Linux the video is saved as AV1 with Opus, which iPhones and some other players do not open. This turns it into one
that plays everywhere:

```sh
ffmpeg -i night.mp4 -c:v libx264 -pix_fmt yuv420p -c:a aac -movflags +faststart night-phone.mp4
```

It all works with no window too, so an agent can write the film, look at its pictures and save it: install
[the skill](#the-agent-skill) and tell it what you want to see, or read [the topic](../../consumer-skills/movie/SKILL.md).
[docs/movies.md](../../docs/movies.md) has the design.

## Read more

| About | Read |
| --- | --- |
| Playing: the keys, the console, what it is compatible with | [docs/shooters-edge.md](../../docs/shooters-edge.md) |
| The menu, settings and config files | [docs/menu-modern.md](../../docs/menu-modern.md), [docs/console.md](../../docs/console.md) |
| Classic enhance, your own textures | [docs/classic-enhance.md](../../docs/classic-enhance.md), [docs/own-textures.md](../../docs/own-textures.md) |
| Servers, TV, the hub, accounts | [docs/servers.md](../../docs/servers.md), [docs/tv.md](../../docs/tv.md), [docs/hub.md](../../docs/hub.md), [docs/accounts.md](../../docs/accounts.md) |
| Recordings: watching them, the file format | [docs/replays.md](../../docs/replays.md), [docs/ged/README.md](../../docs/ged/README.md) |
| The bots | [docs/sebot.md](../../docs/sebot.md) |
| `secli` | [docs/gamecli.md](../../docs/gamecli.md) |
| Mods in C++ | [docs/mods.md](../../docs/mods.md) |
| Changing the code | [AGENTS.md](../../AGENTS.md) |

Every setting and command of each game is in the user manual: `make manual` writes it, and each
[release](https://github.com/barotaliga/ge/releases) carries it.

Shooter's Edge is [GPL version 2 or later](LICENSE.md); a build with Return to Castle Wolfenstein in it is version 3 or later.
