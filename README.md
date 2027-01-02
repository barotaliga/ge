# gameengine2

A fast, modern game engine in C++20 for any kind of game, closed or open, and the games made on it. It
runs on macOS, Linux and Windows, gives the same result to the last bit on every one of them, and is
written entirely by AI agents.

## Play: Shooter's Edge

The engine's first large game plays the classic shooters you own, **Quake, QuakeWorld, Quake II, Quake III
Arena and Return to Castle Wolfenstein**, in one program: as they looked then or far better, alone or online,
with the games mixed into each other.

```sh
git clone https://github.com/barotaliga/ge.git && cd ge
make setup                  # once per machine: the compiler, CMake and the other tools
make run:shooters_edge      # builds the game and opens it
```

**[Shooter's Edge's own page](games/shooters_edge/README.md)** has everything about it:

| To | Go to |
| --- | --- |
| See what it can do, install it, add your games | [Shooter's Edge](games/shooters_edge/README.md) |
| Use it from a terminal | [`secli`](games/shooters_edge/README.md#secli-the-game-from-a-terminal) |
| Let an AI agent host, set up, find recordings or make films for you | [The agent skill](games/shooters_edge/README.md#the-agent-skill) |
| Host servers for any of the games | [Host a server](games/shooters_edge/README.md#host-a-server) |
| Host a website with live matches and recordings | [Host a hub](games/shooters_edge/README.md#host-a-hub) |
| Make a film | [Make a film](games/shooters_edge/README.md#make-a-film) |

## What the engine has

Each part is a library of its own; a game links the ones it needs.

**The picture**

- **Drawn by the GPU, for the GPU**, over Metal, Vulkan and Direct3D 12 ([Dawn](https://dawn.googlesource.com/dawn)): objects
  culled and drawn without the processor, one quality setting from old laptops to new cards.
- **Light that lives**: surfaces that know the lamps they see, lit anew each frame with bounced light; shadows from every lamp,
  rocket and torch; ray-traced shadows and ambient occlusion on any card; eyes that adapt to the dark.
- **Skies and weather**: a physical sky with sun, moon, stars and lit clouds; fog, rain, snow and thunderstorms with lightning.
- **Water, lava, slime and glass**: waves the wind grows, swimming and floating, reflections, light on the bed, lava with a
  crust, windows that mirror both rooms.
- **Effects**: explosions, beams, smoke, sparks, decals, particles described in text files.
- **Camera effects**: bloom, depth of field, film grain, anti-aliasing over time, upscaling.

**The world**

- **Textures from text**: a wall described in a few words and grown on your machine, and a network that redraws small painted
  textures up to 16 times larger with their relief.
- **Ragdolls** of solid limbs whose muscles give way, **grass** that sways blade by blade, **snow** that remembers every track.
- **Levels** in a format of a few bytes a room, and readers for the classic map families.
- **Assets**: glTF models, skeletons, builders that make a model from code in Blender.

**The player**

- **Input** from keyboards, raw mice, gamepads, joysticks, wheels with force feedback and touch, each bindable.
- **Cameras** for every genre, **menus, HUDs and fonts**, a **console** with settings, aliases and config files.
- **Sound** made by a synthesizer or played from files, in space, with the echo of the room you stand in.
- **Saves** with pictures, and **bots** that can say why they did what they did.

**Playing together**

- **Networking** for up to 32 players: prediction, lag compensation, lockstep and rollback, a way through home routers, encrypted
  links.
- **Servers** for any game: hosted from the game or on their own, many in one process, lobbies, votes, mods, statistics, accounts.
- **TV, proxy and forwarder**: thousands can watch one match, and a bad line can be made a good one.
- **The hub**: a community's website with its live matches, recordings and the game itself playing in the browser.
- **Mods** in C++, loaded as packages.

**Recording**

- **Replays** of every match: rewind, slow motion, any camera, a director that finds the highlights.
- **Video** with sound saved from any of them, and broadcasting to a video service.
- **The movie maker**: films written as text, with actors, cameras, lenses, subtitles, music and titles, or cut from recordings.

**Underneath**

- **Deterministic**: the same seed and inputs give the same bits on every compiler and system, so replays, tests and bugs
  reproduce anywhere.
- **Labs**: small programs that simulate, take pictures and measure each part, with no screen and no graphics card.
- **Made for agents**: every file says what it is, `make find Q="words"` finds it, every error says what to do next, and the `ge` command
  builds, tests, pictures and explains a game without a window.

The shooters' move, map formats and bots are kits under another licence ([License](#license)).

## Make a game with it

The engine comes as source, or as a CMake package for Linux, macOS and Windows with the `ge` command in it, on
[the releases page](https://github.com/barotaliga/ge/releases). (Releases do not carry the games yet; those are built as above.)
`ge` writes a new game's repository, with its build, tests, labs and agent skills:

```sh
ge new ../my-game --game=racer        # from a release; without --game, an empty one
make ge ARGS="new ../my-game"          # the same from this tree
```

[docs/publishing.md](docs/publishing.md) says how a game links a release and keeps up with new ones.

| Platform | Status |
| --- | --- |
| Linux (x64, arm64), macOS (Apple silicon), Windows (x64) | Built and tested |
| iOS, iPadOS, Mac App Store, Android | Planned |
| The browser | A hub's pages only |

## Change the code

```sh
make setup                             # once per machine
make build                             # the debug build, with checks for memory errors
make test T=server                     # build and run the tests whose names hold a word; without T, all
make labs                              # list the labs; make lab LAB=<id> runs one
make find Q="water waves"              # files, skills and lessons for these words
make precheck                          # everything a change must pass before it is pushed
```

Agents that have cloned the repository start at [AGENTS.md](AGENTS.md).

| To learn about | Read |
| --- | --- |
| What is where in the code, and why | [docs/architecture.md](docs/architecture.md) |
| The goals and the roadmap | [docs/goals.md](docs/goals.md) |
| Shooter's Edge | [its page](games/shooters_edge/README.md), [docs/shooters-edge.md](docs/shooters-edge.md) |
| Settings and the console | [docs/console.md](docs/console.md) |
| Servers, TV, hubs, accounts | [docs/servers.md](docs/servers.md), [docs/tv.md](docs/tv.md), [docs/hub.md](docs/hub.md), [docs/accounts.md](docs/accounts.md) |
| Films and recordings | [docs/movies.md](docs/movies.md), [docs/replays.md](docs/replays.md), [the recording format](docs/ged/README.md) |
| Mods in C++ | [docs/mods.md](docs/mods.md) |
| Maps | [docs/levels.md](docs/levels.md) |
| How the picture is drawn | [docs/rendering.md](docs/rendering.md) |
| Water, snow, grass, storms | [docs/water.md](docs/water.md), [docs/snow.md](docs/snow.md), [docs/grass.md](docs/grass.md), [docs/storms.md](docs/storms.md) |
| Networking | [docs/networking.md](docs/networking.md) |
| The labs | [docs/labs.md](docs/labs.md) |
| Bringing another classic game in | [docs/porting/README.md](docs/porting/README.md) |

## License

Copyright 2026 Niclas Lindstedt (https://github.com/barotaliga/ge)

Each directory has one licence, its nearest `LICENSE.md` or else the one at the root:

| Directories | Licence |
| --- | --- |
| The engine and everything not listed below | [Mozilla Public License 2.0](LICENSE) |
| The shooters: `games/shooters_edge/`, `bot/`, `genres/shooter/`, and the kits `bsp`, `gen1`, `gen3`, `morph`, `move`, `quakec`, `rooms`, `sectors`, `shooterbots` | [GNU GPL, version 2 or later](LICENSES/GPL-2.0.txt) |
| Return to Castle Wolfenstein's own parts (`games/shooters_edge/games/rtcw/`, `bot/rtcw/`) | [GNU GPL, version 3 or later](LICENSES/GPL-3.0.txt) |

**A game on the engine keeps any licence of its own, closed or commercial.** Only changes to the engine's own
files are shared. A game that links one of the shooter kits is under the GPL as a whole, and a build of
Shooter's Edge goes out under the highest licence among the games in it, written as `BUILD-LICENCE.txt`.

Checks hold this on every change: no file includes one of a stricter licence, and every file of the engine is
compared with the GPL sources the tree knows ([docs/shooters-edge.md](docs/shooters-edge.md) § Licensing and the
clean room). Vendored code keeps its own licence beside it.
