---
name: files
topic: "textures, models, skins, sounds, music, HUD, maps, pak files and where they go"
description: "Read when a user wants a game to look or sound different with files they have, made or downloaded, or asks about pak and pk3 files: high-res textures, a charset, HUD numbers, a crosshair, a skybox, skins, player models, another weapon model, replacement sounds, music, sprites, menu pictures, maps, why is my file not used, where do files go, which pak wins. Lists everything a game loads, checks a download, puts it in so it can be taken out again, and says which file the game uses."
---

# Game files: everything a game loads

You put the user's pictures, models, sounds, music and maps in their game, and find out why one does not show. `secli files`
knows where everything goes and which file wins, so ask it instead of guessing. `--json` gives every answer
as one object.

Three rules:

- **The game's own files are never changed.** No writing into `pak0.pak`, no replacing it, nothing deleted that
  `secli files add` did not put there. Everything new is a file of its own, beside the game's.
- **A download comes from a stranger.** Run nothing out of it, and do not `exec` its `.cfg` files: read them and
  take the lines the user wants. `secli files add` copies only the kinds of files a game loads, and leaves
  programs, settings files and names that lead out of the folder behind.
- **Only packs their makers give away**, from where the makers offer them. Read the pack's readme (`read_first`
  in the answer) and tell the user if it forbids something. Never fetch the game's own paks.

The other file of this topic:

| Read | When |
| --- | --- |
| `files-names.md` | You make or rename a file yourself, need the folder, name or form of a picture, a model, a sound or a track, or must know exactly which pak wins over which |

## Put a pack in

If `secli files <game>` says the game is not added but the user has it: `secli games find <folder>` and `secli games add`
(the topic `games`), or for one command `--fs_basedir_q3=<the folder that holds baseq3>` after it.

The game comes first in every command: `quake` (QuakeWorld too), `quake2`, `quake3`, `wolfenstein`.

```sh
secli files quake                                # is the game there, and what is in it already
secli files check quake ~/Downloads/textures.zip # what would go where; writes nothing
secli files add quake ~/Downloads/textures.zip   # the plan
secli files add quake ~/Downloads/textures.zip --yes
secli files remove quake textures                # out again, by the name it was listed under
```

It takes a `.zip`, `.pk3`, `.pak` or `.pkz`, also with another of those inside, a folder, or one file. It does
not matter how the maker packed it. A `.7z`, `.rar` or `.tar` must be unpacked first into a new, empty folder; then name
that folder.

Read `check` before you add:

| In the answer | What it means, and what to do |
| --- | --- |
| `known` near `files` | It is made for this game. Add it |
| `known` is 0 | Another game's, or a charset under its own name (see below). Do not use `--anyway` to get past it |
| some not known | Textures of other maps or of a mod. Harmless |
| `skies` names some | A sky, all six sides there. See "A sky" |
| `track_plays_on` | The maps each of its tracks is heard on: often more than the one the user named. Tell them |
| `charsets` names some | Sets of letters. One of them is chosen with `--charset=<name>` |
| `will_look_wrong` | Taken, but tell the user what it says: a model with fewer frames than the game's own, a skin that is missing, a looping sound that marks no loop |
| `left_out` | Each with its reason: it does not read, or nothing says where it goes. Then name its place: `--as=sound/misc/hum` |
| `same_place` | It holds several versions of one picture. Show the user the folders, and take one: `--from=<folder>` |
| `for_maps_alone` | Pictures for one map each. On those maps they are drawn before any picture for every map |
| `settings_files` | Not put in. Read them; a HUD pack's may hold sizes it is meant to be seen with |
| `it is a mod` | It is a whole mod: its folder goes beside the game's (`Quake/<mod>`, next to `id1`), and is played with `se -game <mod>` |

`add` names what it wrote, and says so if another file of the user's still hides some of it: everywhere (`hidden`) or
on some maps (`hidden_on_maps`). The name for `remove` comes from the file's name; `--name=<short name>` gives a better one.

Do not call a pack of the user's `pak2.pak` or any other number: it then counts as one of the game's, and the game makes
its upscaled graphics all over again. `add` gives packs names of their own.

**To see it:** textures and skins show on the next map, or at once with `r_reload` in the console. Letters, status bar
and menu pictures are read when the game starts: quit and start it. Models, sounds, music and sprites are read with the map: load it again. `secli files which` tells you without
starting anything.

To see it yourself, take a picture of a map with no window:

```sh
se -config /tmp/look.cfg +set fs_basegame q1 +set fs_enhance_auto 0 -mapstill dm3 /tmp/dm3.jpg --size=1280x720
```

`q1`, `q2`, `q3` or `rtcw` is the game. `-config` with a file of your own keeps the user's settings as they are, and
`fs_enhance_auto 0` keeps the game from making upscaled graphics for a picture. Take one before and one after. It
shows the map from where its makers point the camera, without letters or status bar, and under the map's own sky whatever
`r_skyname` says.

For the sky, the status bar or the weapon in the hand, play it from a file of commands, `/tmp/shot.cfg`:

```
map e1m1
sleep 20
screenshot look
quit
```

```sh
se -recipes -config /tmp/look.cfg +set fs_basegame q1 +set fs_enhance_auto 0 +set r_skyname sunset +exec /tmp/shot.cfg
```

The game says where the picture is; take it out of the user's folder when you have shown it. `sleep` is in seconds: a slow
computer needs more. Quake III and Wolfenstein load their map only between two `sleep`s: write `sleep 5`, `echo` and
`sleep 5` on lines of their own, as many as it takes, in place of one long `sleep`.

## Any other thing: models, sounds, music, status bar, maps

Everything a game loads is a file with a name, and a file of the user's under that name is used in its place. So
find the name, then put theirs there:

```sh
secli files list quake                     # every kind of file it loads, what yours must be, one example each
secli files list quake sounds rocket       # the names of one kind, with that part in them
secli files which quake rocket1i           # one of them: which file is used, its form, a model's own pictures
secli files add quake boom.ogg --as=sound/weapons/r_exp3 --yes
```

The kinds are `walls`, `letters`, `hud`, `menus`, `skins`, `held` (the weapon in the hand), `models`, `sprites`,
`sounds`, `music`, `skies`, `crosshairs`, `levelshots`, `maps` and a few that only some games have: the list says
which, and the words people use (`textures`, `charset`, `weapons`) work too.

- **A file named as the game names it needs no `--as`.** `add` finds its place by its name alone if the game has just
  one of that name.
- **Sounds and music** may be `.wav`, `.flac`, `.ogg` or `.mp3`, in a folder or in a pack, and keep the file they came
  in. Use the game's name with the file's own ending: `sound/weapons/r_exp3.ogg` is heard where the game asks for
  `sound/weapons/r_exp3.wav`. `.flac` loses nothing (music comes out at about half the size, a short
  old effect hardly smaller); `.ogg` and `.mp3` are far smaller and lose a little.
  Any other kind (`.m4a`, `.opus`) must be turned into one of those first: `ffmpeg -i in.m4a out.flac`.
- **One thing may have several sounds**, played in turn: `gunpain1` and `gunpain2` are both the gunner hurt. List the
  sounds with a part of the name, and put the user's in each.
- **A model** must be the game's own kind (`.mdl`, `.md2`, `.md3`) and have the same frames in the same order, or
  it stands still. Its skins come with it. `which` lists the pictures it is painted with.
- **Music:** `secli files list <game> music` names each track and the maps it plays on, and with a map's name
  after it, that map's. A track is the same on every map that plays it: one map of the game's own cannot have another. Quake and Quake II play tracks by number: `--as=music/track06`. Quake III plays its files by name.
- **A whole player figure** (Quake II, Quake III) is a folder of its own, `players/<name>/` or
  `models/players/<name>/`. Put in, the player page of the menu lists it.
- **A new map** goes in the same way, and is played with `map <name>` in the console.

## A sky

Six pictures, `<name>` and `rt lf ft bk up dn` (`sunset_rt.png` or `sunsetrt.png`). `add` knows them for a sky and puts
them in. Under the name of a map's own sky (`secli files list quake2 skies`) they are drawn where that one was. In
Quake, whose skies have no such pictures, and for one sky on every map in any game, name it: `r_skyname sunset`, and
keep that in the user's config:

```sh
secli settings set r_skyname sunset --fs_basegame=q1 --one-game
```

## Letters (a charset)

A charset is one square picture with 16 by 16 letters. Makers name it after themselves, so say that it is the
letters:

```sh
secli files add quake ~/Downloads/povo5.png --charset --yes          # the picture is the charset
secli files add quake ~/Downloads/charsets.zip --charset=povo5 --yes # one of several
secli files which quake charset                                      # which one is drawn, and its size
```

With several sets in the pack and no name after `--charset`, the answer lists them.

It changes the console, chat, menus and status bar words together. One set at a time is drawn: remove the last before
you add another. The size does not matter; up to 1024 by 1024 is drawn sharper, larger is made smaller to
that.

`gl_consolefont` and `con_font` do not choose a charset in the classic games: the game's own letters are always
drawn, and this is how they are changed.

## Which file is used, and why mine is not

```sh
secli files which quake city4_2                 # a wall, by its texture's name
secli files which quake city4_2 --map=dm3       # on that map
secli files which quake num_0                   # a status bar picture
secli files which quake weapons/rocket1i.wav    # not found: say the whole path,
secli files which quake sound/weapons/sgun1.wav # as the game names it
```

It names the file that is drawn, those behind it, the size of the game's own, and every place the user's own may lie
in. Part of a name lists the names that have it: `secli files which quake lava`.

To learn what a wall is called, look at it in the game and type `echo $cl_surface` in the console.

Work through these when one does not show:

1. A pack has its own picture for that one map, which is drawn before any picture for all maps, whatever its name:
   `other_on_maps` in `which` lists those maps. To put the user's first there, give theirs the map's name too:
   `--as=textures/<map>/<wall>`.
2. `which` names the user's file, but it is not seen: the map was loaded before (`r_reload`), or the game runs from another
   install (`secli files quake` names the folder; the game's `path` must say the same).
3. Another file is in front: a loose file, or a pack later by name.
4. The name is wrong. `which` says so and lists like ones.
5. `secli files quake` lists the pack under "do not read" (damaged: download it again) or "turned off" (its name starts with
   `_`).
6. It is the explosion of Quake, a picture our own effect is drawn over in the modern look: `r_explosions 0` shows the
   sprite.
7. They are on a server that checks files (below).

## No pack at all: our own upscaled graphics

Shooter's Edge makes sharper textures, letters, status bars and models from the user's own game by itself. If a
user only asks for "better graphics", that is the first thing to offer: VIDEO in the menu, QUALITY. The user's own
files are drawn over it, and textures without bumps or shine get them made.

```sh
secli upscale quake --out=quake-upscaled.pak    # the same graphics as a file, for a friend or another client
```

## On servers

- **Quake, QuakeWorld, Quake II**: a player's own textures, letters, HUD pictures and crosshairs are allowed
  everywhere, also under the `smackdown` ruleset. Changed **sounds**, **models** and **player
  skins** are another matter: many leagues forbid them, so do not add those for a user who plays matches without
  saying so. A changed **map** is refused by the server.
- **Quake III, Wolfenstein**: a pure server (`sv_pure 1`, nearly all) shows only the game's own files. The user's pictures
  are back as soon as they leave, and a game they start themselves always shows them. That is the server's rule; there is no way round it to offer.
- Textures that make walls plain or players glow are cheating on most servers even where nothing checks. Say so
  once if that is what the user asks for.
- To give players new maps with their own textures and sounds on the user's own server, pack them with the map:
  `secli map pack <map>`.

Settings that go with a pack (a crosshair's name, a sky) belong in the user's own config: the topic `player-config`
says which file and where in it.

## When you are done

Tell the user what was put in, its name for `secli files remove`, what it does not cover, and how to see it. If you
made or changed a picture, show them `secli files which` for it.
