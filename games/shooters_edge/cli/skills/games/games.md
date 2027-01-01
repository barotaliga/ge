---
name: games
topic: "find their games on a disk, check the files and add them"
description: "Read when a user wants a game to show up and play: add Quake, find my old games, is my copy complete, a mission pack, a game on a USB drive or a disc image, SELECT GAME is empty, a file is missing or damaged. Takes them from a folder somewhere to the game in the menu."
---

# Find and add games

The user owns the games (Quake, Quake II, Quake III Arena, Return to Castle Wolfenstein and their mission
packs); `secli` finds their files, checks them and copies them to where the game looks. Nothing in the folders
searched is ever changed.

## 1. Look

```sh
secli games --json                         # what is added already
secli games find <folder>... --json        # what is there, each pack checked
```

With no folder named, `games find` looks through the shops' libraries and the other drives; do that when the
user did not say where, before asking. Any depth works, zips and disc images too, and a game is known by what
its files hold, so folder names do not matter. Checking reads every pack: on a slow disk try `--quick` first
(sizes and lists only), then look again without it in the folder that had something.

| `status` | What to tell them |
| --- | --- |
| `ready` | It can be added. `edition` says full, shareware or demo, or which half of Wolfenstein |
| `added` | They have it already |
| `damaged` | A file is broken: `packs[].problem` and `packs[].bad` name what |
| `incomplete` | `missing` names each absent file and what it holds |
| `not_played` | This build cannot play that one (a demo of Quake III Arena, for one) |

- `missing` on a `ready` game is worth a sentence: shareware Quake lacks episodes 2 to 4, and they may have the
  other file elsewhere.
- `combined` means one game's files were found in two folders and fit together.
- `copies` are other places with the same data. Nothing needs doing about them.
- `unreadable` and `not_looked_in` at the end list folders that would not open and 7z archives. Have them unpack
  a 7z and look again.

## 2. Add

```sh
secli games add <folder>...                # the plan: what would be copied, from where, how much
secli games add <folder>... --yes          # does it
secli games add <folder>... --only=quake2,xatrix --yes
```

Show the user the plan and how much disk it takes, and wait for their yes before `--yes`. `--only=` takes what each
row has under `only`. Have them close the game first: an open window writes its own list of games when it
closes. A mission pack needs its game, so add both at once. What they already have is left alone, and a file
found later joins the game it belongs to.

Then `secli games` lists it, and it is under SELECT GAME the next time the game starts.

## When it does not work

- **Damaged or missing:** only their own disc or the shop they bought it from can replace the file. Have them
  install or copy it again (in a shop's program: verify the game's files), then look again. Never fetch a
  game's packs from somewhere else for them.
- **A pack of a release not known here** is fine as long as it says nothing is wrong: every file in it was read.
- **`--anyway`** adds a game whose file has other bytes than the release but still opens. Only when the user says
  they changed it themselves.
- **Nothing found:** try the folder above, the whole drive, or the disc. An installer that was never run may
  hold the files packed in a way that cannot be read; have them install it.
