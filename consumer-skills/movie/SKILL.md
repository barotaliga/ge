---
name: movie
topic: "make a film or a frag movie, staged or cut from recorded matches"
description: "Use when a player wants to make a film in a game on this engine, from an idea to a finished video: a story played by the game's figures (machinima), a frag movie cut from recorded matches, or both. How to work with the player, finding moments in recordings, every word of the .ges film file with an example (cameras and lenses, actors, dialogue and subtitles, music, effects, title pages, fonts, transitions, credits, config files), looking at stills and sheets, changing it, and saving it for a video site or a video editor. All of it works with no window open."
---

# Making a film

A film is a text file, `night.ges`, in the game's `movies` folder. You write it, look at it as
pictures, change it, and save it as a video. The game does the acting and the filming.

## The way of working

1. **Ask the player** what you cannot guess, once and together: what it is about, how long, staged or
   from recordings (and which, and who the hero is), the mood, the music and voices they have, and
   where it goes (a video site, or their own video editor).
2. **See what there is.** `movie_has <film>` in the game's console lists figures and their animations,
   effects, things to hold, models, sounds, fonts and, for each recording, who is in it, when they lived
   and what happened when. It needs a film to ask for: begin with the lines that name the `game`, the
   `map` or the `demo` files, one `camera` at any place and one empty scene. Ask one kind at a time
   (`movie_has night figures`): `figures`, `effects`, `things` (to hold), `fonts`, `maps`, `models`, `sounds`,
   `demos`. A sound of the game's own is written as it is listed, `sound/misc/bell.wav`.
   **Find the place** with a scouting film: two figures where the map's own stand (`<game's CLI> map ents <map>`
   lists them; a place it prints can stand in the film as it is), six or eight cameras round them,
   `cut to` and `wait 0.5` for each. Its `movie_map` gives the ground with numbers to read places off, its sheet what each corner looks like.
   A recorded match on the map you stage on ties the two together.
3. **Write the outline first**: the scenes in order, each with one line of what it is for and how long.
   Show the player that, not the file.
4. **One scene at a time.** Write it, `movie check` it, look at its sheet, change it. Then the next.
5. **Look with your own eyes.** Read the sheet as a picture: is the one who matters in the picture, large
   enough, not cut off, not behind a wall? Does each cut show something new? Never tell the player a scene is
   good unseen.
   **Then look at it from above**: `movie_map night scene 2` draws the map with everyone's way, the camera's
   with what it sees, and the times along them, from the side too when someone leaves the ground. Do
   it before any drawing of pictures when you stage actors: it shows at once that two meet at the
   same time and place, that a camera looks past the one it is for, or that a way goes through a wall.
   Never save a film whose map you have not looked at.
   A sheet does not move, so also run `movie_trace` on every scene: it finds what shakes, jerks, slides or
   stands in a wall. Never show the player a film before it says that nothing looks wrong, or before
   you have looked at each line it gives.
6. **Titles, sound, subtitles** once the pictures hold. Then the whole film's sheet by its cuts.
7. **A rough video** for the player to watch, their changes, then the real one.

A film of one to three minutes is long. Shots of 2 to 5 seconds; shorter as it gets faster. A pause
before the big moment, and one after it.

### With no window

The game's own program runs the console's commands and quits:

```sh
<game's program> -hidden -config check.cfg -logfile film.log +exec film.cfg   # film.cfg, in the game's settings folder, a line each:
                                       #   movie_trace night   movie_sheet night cuts   movie_then quit
<game's CLI> movie check night.ges     # every line that does not read
<game's CLI> movie show night.ges      # its scenes, cameras and files
<game's CLI> movie guide               # this text
```

What is asked for in a row is done one after the other, and `movie_then <command>` runs after all of it.
`-config` names a scratch file for the settings, so the player's own stay as they are.
`<game's CLI> path` names the folders, `settings` and `movies` among them; make the two yourself when they are
missing. Name the game on the command line when the program plays several (`+set` and its words, before
`+exec`).

**Look in the log after ten seconds.** When it ends with `couldn't exec` or `no game yet`, the program opened
another game or none, and it will wait for ever: stop it, and name the game. `no install of ... is set
(<setting>)`: add `+set <setting> "<the game's folder>"`, which is `install` in `<game's CLI> path`.
The answers are the lines with `console:` in the log; the rest is the program's own. Pictures land in
`movies/stills`. A second save or sheet does not write over the first: it is `night-2.mp4`, so look at
the newest. Without a graphics card the first run on a map takes several minutes (the map's light is worked out
once), later ones a minute or two before the first picture: run it in the background, and put all you want to
know in one cfg. On a machine with no screen run it under `xvfb-run -a` with
`SDL_AUDIO_DRIVER=dummy` set. How good the picture is, is the player's own setting, not the film's: for the
last save name it on the command line (`+set r_quality 10`, the best; 0 is the plainest and by far the quickest).

| Command | What it gives |
| --- | --- |
| `movie_has night [a kind or any word]` | what the game and the recordings have; a word keeps only the lines with it |
| `movie_sheet night scene 2 [12]` | that many pictures of a scene on one, evenly spread |
| `movie_sheet night cuts` | one as each shot begins and as each camera move is done |
| `movie_still 0:12.4 4k` | one picture, large, of the film that is playing |
| `movie_map night [scene 2]` | the map from above and from the side: who is where when, the camera's way and view; a picture a scene and one of the whole film, in `movies/maps` |
| `movie_trace night [scene 2]` | what looks wrong as it moves, each with its time and who; and a file of the camera and every model, 60 rows a second |
| `movie_save night rough scene 2` | a small quick video of one scene |
| `movie_play night`, `movie_seek 1:05`, `movie_pause`, `movie_scene 2`, `movie_where` | in a window: played, one scene over and over as the file is saved again; where the camera is, as a film writes it |
| `movie_save night` | an `.mp4` to send or put on a video site as it is; `720p30`, `1080p60`, `4k60`, `2560x1440@30` |
| `movie_save night upright` | 1080x1920 for Instagram, TikTok and YouTube Shorts (§ For a phone); the word `upright` goes with `movie_play`, `movie_still`, `movie_sheet` and `movie_trace` too |
| `movie_save night editor` | a lossless `.mov` with voices, effects and music apart and the subtitles beside it, for an editor on Windows or Linux; a Mac's own players cannot open it |
| `movie_save night prores4444` | the same for a Mac, where it is made and plays everywhere; `prores` and `prores422` are smaller |
| `movie_pack night` | `night.gesz`: the film with all its files and a checksum of each, to pass on; whoever plays it is told of a damaged or missing file, and of a map that is another version than yours |

Tell the player how: start the game, open the console (the key left of 1) and type the line. The video lands in
`movies`, which `<game's CLI> path` shows (name the game there too when the program plays several). Saved on Linux,
it does not open on a phone: § When it goes wrong has the one `ffmpeg` line that mends it.

## A whole film

A title page, a scene from a recording, a staged one, and the end:

```ges
movie "The last quad"
by "Ada"
game quake
map e1m1                              # for the staged scenes; a recording has its own
picture 2.39                          # a cinema's shape, with bars; or: picture 16 to 9
config night.cfg
demo final final-dm3.ged
player ada "Ada"
mark lift 480 -300 88
mark hall 480 100 88 facing 90
actor rook figure player holds shotgun at lift
actor knox figure player colours 4 13 at hall facing rook
camera chase behind ada 110 up 26
camera wide at 560 -420 180 looks at rook lens 35
camera close at 440 60 100 looks at knox lens 85 aperture 2
titles colour gold

page "Opening" over 101820
  rook shown at 0.75 0.5 size 0.8 turned 40 turning -10
  rook plays run for 4 meanwhile
  title "Ada presents" at 0.3 0.45 size 0.1 comes sliding right goes fading for 4

scene "The quad" from final 4:12 to 4:20 with dissolve 1
  music theme.flac volume 0.7
  cut to chase
  on 4:17 speed to 0.25 over 0.3      # slow as the rocket lands
  on 4:18 cut to eyes of ada
  on 4:19 speed to 1 over 0.2

scene "After" with black 1
  cut to wide
  wide pushes in 60 over 4
  rook walks to hall
  rook says "Was that you?" voice rook-01.wav
  cut to close
  knox says "Who else?"
  close dolly zooms to 0.5 over 2
  fade out over 1

page "The end"
  credits over 10
    "Directed by" "Ada"
    "Filmed on" "dm3 and e1m1"
    ""
    "Thank you for watching."
  end
```

`#` begins a comment. Words with spaces stand in quotes. A place is a mark's, an actor's, a prop's or a
camera's name, or three numbers `x y z` as the game counts them (its own position command, or
`movie_where`, gives them). Times are seconds or `minutes:seconds`.

## When things happen

One line after another. A walk, a spoken line, an animation, a title, a fade and `wait` hold up the next
line until they are done, and so does an effect on its way `from` one place `to` another, so that what it
does there is the next line; a cut, a camera's move, a look, a turn, a shot, a sound, an effect at a place do not. So
after `turns to 90 over 0.5` and after `fires at` comes a `wait` before the cut, or nobody sees it. And a scene of
nothing but cuts and camera moves lasts no time: give it a `wait`.

```ges
map hall
actor rook figure guard at 0 0 0
actor knox figure guard at 80 0 0
camera wide at 40 -200 60 looks at rook and knox
scene "Together"
  cut to wide
  wait 0.5
  rook walks to 60 0 0 meanwhile      # the next line begins with this one
  knox looks at rook
  together                            # all of these at once; on when the last is done
    rook says "Now."
    in order                          # inside it, a run of lines one after another
      wait 0.6
      knox plays wave
    end
  end
  at 6 sound bell.wav                 # that far into the scene
```

In a recording's scene `on 4:17 <line>` begins when the recording is there. A line of `at` or `on`
does not hold up the others.

## Above the scenes

| Line | |
| --- | --- |
| `movie "<name>"`, `by "<who>"`, `game <game>`, `map <map>` | what it is and where |
| `picture 2.39`, `picture 16 to 9` | the picture's shape; without it the window's |
| `fov 75`, `sensor 24` | the field of view a film begins with; the height in mm a lens is seen over |
| `config <file>`, `set <setting> <value>` | the look, § Its look; in a scene too |
| `mark <name> <x> <y> <z> [facing <degrees or name>]` | a place by name; in a scene too |
| `actor <name> figure <figure> at <place>` or `model <file>` | with `facing`, `skin <skin>`, `colours <top> <bottom>`, `holds <thing>`, `scale <n>`, `hidden` (until it `appears`) |
| `prop <name> model <file> at <place>` | something that only stands, or is moved by the film |
| `camera <name> ...` | § Cameras; in a scene too |
| `demo <name> <file>`, `player <name> "<name in it>"` | a recording, and someone in it (or `#3`, by number) |
| `font <name> <file>`, `titles ...`, `subtitles ...` | § Pages and titles |

## Scenes

`scene "<name>"` is a staged one on the film's map, as long as its lines take. `speed to 0.25 over 0.3`
puts everyone in it in slow motion while the cameras, words and sounds go on as they were.
`scene "<name>" from <demo> <when> to <when> [at speed <n>]` is a stretch of a recording, as long as the
stretch; the same moment may be shown again from elsewhere. `speed to 0.25 over 0.3` slows it, `speed to 1`
brings it back. The players of a recording go where it was recorded; everything else (cameras, music, titles,
effects) works in it. Where they face and look can be said, for that scene: `ada turns ahead` (the way she
goes), `ada turns to 90`, `ada looks at bo`, `ada looks up 15`; `ada looks as recorded` gives it back. A staged actor cannot walk into it.

Good kills: begin 2 to 4 seconds before, so one sees what they are up against; slow down only the
last half second; end a second after. Show the victim's side once. Not every kill needs slow motion.

`with <how> [<seconds>]` at the end of a `scene` or `page` line is how it follows the one before:
`dissolve`, `black`, `white`, `flash`, `melt`, `wipe left` (or `right`, `up`, `down`); a cut without it. Most
should be cuts; a dissolve says time or place changed.

## Actors

```ges
map hall
mark door 120 40 0
mark desk 200 40 0 facing 180
actor rook figure guard at 0 0 0 hidden
actor knox figure guard holds torch at desk
prop crate model crate.mdl at 60 80 0
camera wide at 100 -200 80 looks at rook
scene "Everything they do"
  cut to wide
  rook appears at 0 0 0
  rook walks to desk via door         # or runs to; round walls by itself where the game knows a way
  rook turns to 90 over 0.5
  rook looks at knox                  # with head and eyes, as it goes on; looks ahead: no more
  rook looks up 20                    # or down, left, right, degrees off the body: looks left 40 down 10
  rook looks ahead
  rook turns ahead                    # the body the way it goes, as it is when walking or jumping
  rook says "Hello there." voice hello.wav
  rook says "Well?" for 1.6           # without a voice: how long it stays
  knox plays wave                     # an animation of its figure, once
  knox plays fall and stays           # and its last picture kept
  rook holds shotgun                  # or: holds nothing
  rook fires at crate                 # a rocket launcher's rocket flies and bursts there: no `effect rocket` beside it
  crate moves to 60 200 40 over 3 evenly     # carried, not walked: a lift, a flying thing
  rook jumps to desk high 60          # one throw through the air, its top 60 over the higher end
  rook stands                         # stops what it is doing
  knox dies                           # as its figure usually does
  knox appears at desk                # alive again, or someone else who looks the same
  knox dies playing fall toward 90 force 200     # in an animation, pushed that way
  knox appears at desk
  knox dies ragdoll from rook force 700 up 35    # a ragdoll, thrown away from rook (`limp` is the same)
  knox appears at desk
  knox dies gibbed from rook force 500           # to pieces
  rook leaves                         # gone from the scene
```

People of another classic game stand in the same scene when that game's files are on the computer:
`actor ranger figure quake:player holds rocketlauncher at door`, `actor marine figure quake2:player skin male/grunt
holds railgun at gate`, `effect quake2:bolt from gate to door`. Each keeps its own size, weapon and deaths; `scale 1.7`
changes the size. `movie_has <film> figures` lists everyone.

Who shoots somebody fires AT HIM: `rook fires at knox`, and his `dies ... from rook` line comes as the shot
lands. Fired at a mark near him it is drawn passing by, and he falls to a shot that missed. Look at every hit on
a sheet of its scene (`movie_sheet`): the first `movie_still` of a run shows no beam yet. Everyone has his
game's first weapon in his hands unless a `holds` line names another; `holds nothing` empties them and his arms
hang. Give each game's people their own game's weapons, which are the ones drawn in their hands.

Dying: `force` is the speed the body leaves at in units a second: 100 a shove, 300 a shotgun, 700 a rocket, over
1000 a joke. `up` is how steep, in degrees. Put the cause on the same moment: `effect explosion at desk`, then
the `dies` line. Give a thrown body a wide, still camera and `speed to 0.3` as it flies.

Without a voice a line stays up for as long as it takes to read. With one, the mouth moves to it. Voices
are made in another program, as `.wav`, `.flac`, `.ogg` or `.mp3`; ask the player to record them, or leave subtitles.

### A player's own run, done by an actor

What a player did with their own keys and mouse, or someone in a recorded match, an actor in the film does
again: the same way, jumps, turns, looks and shots. Use it whenever a move must look like a person's: a
strafe jump, a dodge, a run over a map's ledges.

```sh
<game's CLI> controls film jump.controls jump.ges       # jump.motion, and a first film that plays it
<game's CLI> controls film jump.controls run.motion --from=2 --to=6.5    # a piece of it alone
```

The recording comes from `controls_record jump` ... `controls_stop` in the console (the file is in the folder
`controls_folder` shows), from a match with `controls cut`, or from a movement script of yours:
`controls_play lava.moves record=lava fast quit` plays it once and records the run. The `move-scripts`
skill has all three. Put the `.motion` beside the film:

```ges
map hall
mark door 120 200 0
actor rook figure guard at door
actor knox figure guard at 500 60 0
camera wide at 40 40 90 looks at rook
scene "The same run, three times"
  cut to wide
  rook acts run.motion                          # where it was recorded, in the same time
  rook acts run.motion at door facing 0         # begun somewhere else, and turned
  together
    rook acts run.motion at door over 5         # slower
    knox acts run.motion here                   # from where they stand, the way they face
  end
```

- Any figure of any game does it, on any map. What was ground is set on the ground that is there; a jump keeps
  its height and length, so give it room. `movie_map` shows where it goes, and a way through a wall is said.
- The legs run on through the air in a running jump, unless the figure has a jump animation of its own.
- On another map than it was made on, say where with `at`.
- The next line waits until it is done. What they hold is the film's: a `holds` line before it.
- `run.motion` is text, a line a moment: seconds, the place, the way they look and how far up, then `air`,
  `fires` or `leaps`. Take `fires` off a line, cut lines at either end, or write one of your own.
- It is close, not exact: a recording says where the player was four times a second, and the rest is worked out.
  Crouching is not shown.

## Faces and limbs

```ges
map hall
actor rook figure guard at 0 0 0
actor knox figure guard at 90 0 0 facing 180
camera face ahead of knox 42 up -2 side 8 looks at knox lens 85 aperture 2
camera wide at 40 -200 60 looks at rook and knox
scene "Without a word"
  cut to face
  knox smiles 0.6 over 0.8            # how much (0 to 1, all the way without it), how slowly
  wait 1.5
  knox eyes left                      # the eyes alone: left, right, up, down, each with how much; or at rook; ahead
  knox raises an eyebrow              # left eyebrow, right eyebrow, eyebrows; lowers the same way
  wait 1
  knox frowns and squints 0.5 over 0.4     # the frown takes the smile's place; what `and` joins comes at once
  knox says "You again."              # the mouth speaks on top of whatever the face does
  knox looks surprised for 1          # angry, sad, scared, surprised, doubtful, disgusted, sleepy; `for`: then gone again
  knox blinks
  knox winks right
  knox face jaw 0.4 over 0.2          # one part by itself, -1 to 1
  knox relaxes over 1                 # face and limbs back to what they were
  cut to wide
  knox bends left elbow 60 over 0.5   # degrees more than his animation has it; 0: as the animation again
  knox bends right shoulder 20 sideways 70 twisted 10
  knox bends neck 25
  rook head size 1.8 over 1           # head, arms, hands, legs, feet; `left hand size 2`
  wait 2
```

- `smiles`, `grins`, `smirks` (`smirks right`), `frowns` and the `looks ...` words are moods: one at a time, each
  takes the last one's place. Mix two in one line: `looks sad 0.4 and surprised 0.6`. Everything else adds up.
- Nobody believes his eyes at once. Give it beats, close, with nothing said, and the word at the end:

  ```
  knox stares
  knox looks doubtful over 0.3
  wait 0.8
  knox blinks
  wait 0.3
  knox blinks
  wait 0.3
  knox looks surprised over 0.15     # fast: a slow surprise looks bored
  knox bends neck -12 over 0.15      # the head goes back with it
  wait 1.2
  ```
- The parts of `face`: `corner` (of the mouth, up or down), `wide`, `jaw`, `lip` (the upper one), `lid` (1 shut, -1
  wide open), `brow`, `knit` (the brows together), `look` and `lift` (the eyes), `puff` (the cheeks). `corner`, `lid`
  and `brow` have a left and a right: `face left lid 0.5`. Left is his own left.
- The joints of `bends`: neck, waist, and left or right shoulder, elbow, wrist, hip, knee, ankle, or both of them:
  shoulders, elbows, wrists, hips, knees, ankles. What `size` takes: head, arm, hand, leg or foot with a side, or both. The first number bends as such a joint does: an arm up in front, an elbow
  shut, a head down. None goes further than a body's does. Feet do not stay on the floor and a hand that leaves
  a rifle leaves the other one holding it, so look at a still.
- Someone whose face you direct blinks now and then. `knox stares` stops that until he `blinks` or `relaxes`.
- It shows only close: a lens of 85 or more and the camera 40 to 60 away, level with the eyes. 0.4 to 0.7 is
  someone feeling it, 1 is a cartoon. Hold a face a second before the cut; change it on a reaction, not on a word.
- Faces were painted for far away. A figure behind a full helmet or a visor has none that moves (the film says so
  when it is read). Look at a still of every close shot and take less where the paint shows its stretch.
- A recording's players do it too: `ada smiles`.

## Following a rocket

```ges
map hall
mark arch 200 340 60
mark side 60 200 0
actor rook figure guard at 60 60 0
actor knox figure guard at 300 340 0
camera ride behind shell 90 up 16 lively 0.7 lens 24
camera blast at 200 200 60 looks at knox lens 35
scene "One rocket"
  cut to ride
  knox runs to side at speed 200 meanwhile
  effect rocket from rook to knox via arch homing at speed 400 as shell
  0.15 before shell lands cut to blast
  0.15 before shell lands speed to 0.12
  when shell lands effect explosion at knox
  when shell lands knox dies gibbed from shell force 900
  0.2 after shell lands speed to 1 over 0.4
  wait 1
```

- `as shell` names what is shot (once in a film). Its line lasts until it lands, unless it ends in `meanwhile`. `via` bends its way through
  marks, `homing` follows someone who moves (write his walk above the shot), `high 120` throws it in an arc.
- `lively` is how much a following camera swings about: 0 none, 0.5 some, 1 a lot. `ride lively 0.2 over 1`
  changes it, `ride lively off` ends it. Keep it for what flies fast; people are followed without it.
- `when shell lands`, `0.15 before`, `0.2 after` count the fight's own seconds, so slow motion moves nothing.
- Cut away before it lands: a camera behind a blast sees only smoke. Put the next one to the side, and slow
  down on the same moment.
- In a recording: `shot rocket by ada on 4:16.2 as shell`, then the same lines. A wrong time is answered with
  the nearest ones.

## Cameras

A camera stands `at` a place, or keeps `behind <actor> <n>` (or `ahead of`) with `up <n>` and `side <n>`. It is
aimed by `looks at <who>` (`and <who>`: the middle of them), or `facing <degrees>` and `tilt <degrees>`.
`up` is counted from their eyes: `up -6` is a little under them, as most close shots want. `looks at` someone
is at their eyes, at a mark as high as who would stand there, at `x y z` that very point. A figure that
stoops has its face lower than its eyes are said to be: if the sheet shows it low in the picture, look at the point.
A camera `ahead of` someone goes round with them when they turn, and goes on for a moment after: for a close-up
just after a turn, one that stands `at` a place.

```ges
map hall
actor rook figure guard at 0 0 0
actor knox figure guard at 80 0 0
camera wide at 40 -200 60 looks at rook lens 28
camera close at 60 -40 56 looks at knox lens 85 aperture 2 focus on knox
camera low at 0 -90 12 facing 90 tilt 15 roll 3 fov 60 handheld 0.3
camera face ahead of rook 60 up 50 side 8 looks at rook zoom 1.5 focus 60 aperture off
scene "Every move"
  cut to wide
  wide pushes in 60 over 3            # and pulls back 60: a dolly
  wide slides left 40 over 2          # or right: a track
  wide rises 80 over 3                # and sinks: a crane
  wait 3
  cut to low
  low pans right 30 over 2            # or left; the head turned
  low tilts up 10 over 2              # or down
  low rolls left 5 over 2             # or right
  low handheld off
  low shakes 0.8 for 0.7              # a blast near by
  wait 2
  cut to close
  close lens to 135 over 2            # or zooms to 2, or fov to 40
  close focuses on rook over 1        # the sharpness moves from one to the other
  close focuses at 120 over 1
  close aperture to 1.4 over 1
  close orbits knox 180 over 6
  wait 6
  cut to wide
  wide moves to 0 -300 200 via 100 -250 120 over 5     # its own way, still aimed at rook
  wide looks at rook and knox over 1
  wide follows rook behind 90 up 30 side 20 over 1
  wide follows knox ahead 90 over 1
  wait 5
  cut to close
  close dolly zooms to 0.4 over 1.5 suddenly
  wait 2
  cut to eyes of knox                 # through their eyes
  wait 1
```

A move begins and ends gently; `evenly` is one pace throughout, `suddenly` is a start with a jerk.

| To say | Do |
| --- | --- |
| where we are | a wide lens (20 to 28 mm), high or far, slow or still |
| two who talk | over one's shoulder at 50 mm, then the other; stay on the same side of both |
| what they feel | 85 mm, `aperture 2`, close, at the height of the eyes; a slow push in |
| strength, threat | from below; weakness from above |
| dread, a sudden understanding | `dolly zooms to 0.4`: they keep their size as the room opens behind them |
| speed | behind them, a wide lens, low |
| unease | `handheld 0.3`, `roll 5` |

## Effects, sound, light

```ges
map hall
mark hall 100 0 40
actor rook figure guard at 0 0 0
camera wide at 40 -200 60 looks at rook
scene "Everything else"
  fade in over 1 meanwhile
  cut to wide
  music theme.flac volume 0.6 over 2  # over: how long it takes to come in
  sound bell.wav at hall volume 0.8   # without a place it is heard everywhere
  effect explosion at hall
  effect rocket from hall to rook at speed 900
  trigger door1                       # a thing of the map's own, by the name it has there
  wait 3
  music stops over 2
  fade out over 1
```

Music is lower by itself while someone speaks. A file is looked for beside the film first, then in the game.

## Pages and titles

A `page` is a scene with no world: `over <colour>` or `over picture <file>`, black without either. Someone
is `shown at <across> <down>` (0 to 1 each) with `size` (their share of its height), `turned` and `turning`
(degrees a second), and plays, holds and speaks as anywhere.

```ges
font poster fonts/poster.ttf
font theirs game
titles font poster colour gold size 0.09
subtitles font typewriter colour white size 0.05
actor rook figure guard at 0 0 0
page "Presents" over picture wall.png
  rook shown at 0.7 0.5 size 0.9 turned 45 turning 20
  together
    rook plays run for 5
    picture logo.png at 0.25 0.3 size 0.3 comes growing 0.8 goes at once for 5
    title "Night" "watch" at 0.3 0.6 font theirs aligned left comes typing goes sliding down for 5
  end
page "Three hours earlier" over black with wipe left
  title "Three hours earlier" comes fading 1 goes fading 1 for 3
page "Thanks" over 101820 with flash
  credits over 8 colour e0d8c0
    "Rook" "Himself"
    "The end"
  end
```

`title "<row>" "<row>"` works over any scene too. All of them take `at <across> <down>`, `size <share of
the height>`, `font`, `colour`, `aligned left`, `right` or `middle`, and `comes` and `goes` with a way and a time:
`fading`, `sliding left` (`right`, `up`, `down`), `growing`, `typing`, `at once`. A colour is six digits
with no `#` (`e0d8c0`), or white, black, grey, red, orange, gold, yellow, green, cyan, blue, purple, pink or
brown. A font is a TrueType file, a picture of 16 x 16 console letters, `game` for the
game's own, or one of the engine's by name (`movie_has <film> fonts`).

`font theirs game` is the game's own letters under a name of yours; without that line no font is called `game`.
A title too long for the picture goes on over two rows: about 11 letters fit one at size 0.12. Look at a picture of it.

## Its look

`config night.cfg` is a list of the game's own picture and sound settings, for the whole film above the
scenes or for one scene in it; `set <setting> <value>` is one. Nothing of the player's own is changed: theirs
are back when the film ends. Commands, binds and passwords in it are left out. `<game's CLI> settings list` names them.
Faces too dark is the usual fault: in Quake `set gamma 0.8` (less is brighter), or stand them under one of the map's lamps.

## For a phone: Instagram, TikTok, YouTube Shorts

`movie_save night upright` gives the same film as 1080x1920, drawn upright, not cut out of the wide one. The camera is
turned on its side as a phone is: people are as large as they were, the sides of the wide picture are gone, and there is more above and below.
Two whom a camera `looks at` both stay in the picture (its lens is made wider, up to twice). Titles and subtitles are made to fit
and keep clear of the sites' buttons and captions, which cover the top 14% and the lower 35% of the picture.

Look at it before you save it: `movie_sheet night upright` and `movie_trace night upright`, which also names whoever `speaks outside the
upright picture`. Where a shot needs another framing upright, give a line for one shape only; every other line is for both:

```
camera both at 40 -200 60 looks at rook and knox
only upright camera talker at 300 120 60 looks at knox lens 50
scene "In the hall"
  only wide cut to both
  only upright cut to talker
  only upright set r_gamma 1.2
```

`only` goes before a line that is whole by itself, not before `scene`, `page`, `together` or `credits`. What usually needs it:
a figure at the far side of a wide shot, a title beside somebody (put it over them), a page with figures side by side.

- Keep it short: YouTube takes 3 minutes as a Short, TikTok 3 from every account, Instagram 15. The save says when it is longer.
- Begin with what happens: nobody waits for a slow opening on a phone.
- On a Mac and on Windows the file goes up as it is. On Linux the save ends with the `ffmpeg` line that makes H.264 and AAC of it: run that
  and put up the `-phone.mp4`; Instagram and TikTok do not take the first.

## When it goes wrong

- `movie_trace` says someone `is hidden from` a camera `by a wall`: it films the wall, so move the camera
  or the one it looks at.
- `movie_trace` says the camera `is pressed by a wall` or `stands in a wall`: another place for it, or
  nearer behind. It `whips round`: someone passes close by; farther off, or a cut before. Someone
  `leaps` or `whirls` in view: put a cut there. A player `never turns`: the recording does
  not say where they look, so say `ada turns ahead`. A player of a recording `slides` or `skips`: the
  recording is so; take another moment of it. Its file has, picture by picture, `step` (how far it went)
  and `change` (how much that differs from the picture before: near 0 is smooth).
- Someone `dies from rook, but the shot passes 74 units from` them: the viewer sees it miss. Fire at who dies
  (`rook fires at knox`), not at a place, no more than a second before the `dies` line.
- The film does not open on a phone: it was saved on Linux, which makes AV1 with Opus. Turn it into what
  every phone plays before you send it: `ffmpeg -i night.mp4 -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac
  -b:a 320k -movflags +faststart night-phone.mp4`. Films saved on macOS and Windows are so already.
- A line that does not read is named with what may stand there. All are named at once: fix them all.
- An arrival or an effect is not noticed: it is too small in the picture. Nearer, or a longer lens.
- Black pictures: in a sheet of `cuts`, where a fade begins or ends, they are right. Else no `cut to` yet, a camera inside a wall, or a `fade out` with no `fade in` after it.
- Someone is not there: `hidden` with no `appears`, or `leaves` before.
- The film is shorter than meant: camera moves do not hold it up; `wait`.
- A walk through a wall: name marks on the way with `via`.
- `movie_trace` says someone is walking and its feet will slide: the walk before is not over as the animation
  begins. A shorter way, or no `meanwhile`. An animation `goes back`: played again before it was over; `wait`.
- A rocket or a grenade `slides on one frame`: it has no feet. Nothing is wrong.
- Films do not play on a server someone else runs, or under a competition's rules.
