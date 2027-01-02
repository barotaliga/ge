# Movies: films made in the game

A film is a text file, `night.ges` (game engine script), that says who is there, where the cameras
stand and what happens, a line at a time. It plays inside the game, can be paused and sought like a
recording, and is saved as a video. Its actors are the game's own figures walked and spoken by the
film, or the players of recorded matches (`.ged` and every format the game reads), or both.

`engine/movie` (`ge::movie`) does all of it but the drawing: each game hands in what its figures can
do and draws a moment (§ What a game hands in). Rows: M197, M198 (pages, fonts, transitions, credits), M199.
For an agent who makes films with a player: [`consumer-skills/movie/SKILL.md`](../consumer-skills/movie/SKILL.md).

## A first film

Put this in the game's `movies` folder and type `movie_play night`:

```
movie "Night watch"
game quake
map e1m1
picture 2.39                          # bars above and below, as in a cinema

mark lift 480 -300 88                 # x y z as the game counts them (movie_where, getpos)
mark hall 480 100 88 facing 90
actor rook figure player holds shotgun at lift
actor knox figure player colours 4 13 at hall
camera wide at 560 -420 180 looks at rook lens 35
camera low at 440 60 100 looks at knox lens 85 aperture 2

scene "The lift"
  fade in over 1 meanwhile
  cut to wide
  wide pushes in 60 over 4
  rook walks to hall
  rook says "Did you hear that?" voice rook-01.wav
  cut to low
  low dolly zooms to 0.4 over 1.5
  effect explosion at lift
  knox plays pain1
  fade out over 1
```

The game stays open beside the text: save the file and the film goes on from the same moment with
its new words. A line that does not read is named in the console with what may stand there, and the
last good film stays up.

## When things happen

One line after another. A walk, a spoken line, an animation, a title, a fade and `wait` hold up the
next line until they are done, as does an effect on its way `from` one place `to` another; a cut, a
camera's move, a look, a sound, an effect at a place do not. A line that
ends in `meanwhile` lets the next begin with it. `together` ... `end` begins every line in it at once
and goes on when the last is done; `in order` ... `end` inside it is a run of lines.
`at 1:02.5 <line>` begins a line that far into its scene, `on 0:41 <line>` when the scene's recording
is there; `when shell lands` and `0.15 before shell lands` go by something shot. Times are seconds or minutes and seconds.

A **scene** is what the maker says it is: a stretch of the film with its own directions, and its own
cameras, marks and config if it wants them.

## What stands above the scenes

| Line | What |
| --- | --- |
| `movie "<name>"`, `by "<who>"`, `game <game>`, `map <map>` | What it is and where it plays |
| `picture 2.39` or `picture 16 to 9` | The picture's shape; without it the window's |
| `fov 75`, `sensor 24` | The film's own field of view; the sensor's height in mm a lens is seen over |
| `config <file>`, `set <name> <value>` | The look (§ Its look) |
| `mark <name> <x> <y> <z> [facing <degrees or name>]` | A place by name |
| `actor <name> figure <figure>` or `model <file>` | with `at`, `facing`, `skin`, `colours`, `holds`, `scale`, `hidden` |
| `prop <name> model <file> at <place>` | Something that only stands, or is carried by the film |
| `camera <name> at <place>` or `behind <actor> <n> [up <n>] [side <n>]` | with `looks at`, `facing`, `tilt`, `roll`, `lens`, `fov`, `zoom`, `aperture`, `focus on`, `focus <n>`, `handheld <0..1>` |
| `font <name> <file>`, `titles ...`, `subtitles ...` | § Pages, titles and transitions |
| `demo <name> <file>`, `player <name> "<name in it or #n>"` | Recordings and who is in them |

`mark` and `camera` may also stand in the scene that uses them.

## The directions

**Anyone:** `cut to <camera>`, `cut to eyes of <actor>`, `wait <t>`, `fade in|out over <t>`,
`title ... for <t>`, `picture <file> for <t>`, `music <file> [volume <n>] [over <t>]`, `music stops over <t>`,
`sound <file> [at <place>]`, `effect <name> at <place>` or `from <place> to <place> [at speed <n>]`,
`shot <kind> by <player> as <name>` (one in a recording),
`trigger <thing of the map>`, `speed to <n> over <t>` (slow motion, below).

**An actor:** `walks to`, `runs to`, `moves to` (carried), `jumps to <place> [high <n>]` (thrown), `acts <file.motion>` (§ A player's own movement), `stands`, `appears [at]`, `leaves`,
`looks at <who, and who>`, `looks up|down|left|right <n>`, `looks ahead`, `turns to <n or who>`, `turns ahead`, `says "<words>" [voice <file>]`,
`plays <animation> [and stays]`, `holds <thing>`, `fires [at <who>]`, `dies`, and what the face and the limbs do (§ Faces and limbs). Ways go round walls where the
game knows a way; `via <mark>` says which.

A **jump** goes in one throw from where they are, falling as the game's things fall: how high decides
how long it takes. `high <n>` is how far over the higher of its two ends its top is (without it, thrown
at 45 degrees); `over <t>` or `at speed <n>` says how long instead, and with `high` too it floats or
snaps as it must. `moves to ... evenly` is one pace from its first moment to its last, so several in a
row are one movement; without it each starts and stops gently.

**How they die.** `knox dies` is the way the game's figure usually does. `dies playing death3` is one of its
animations, `dies ragdoll` (or `limp`) a body whose muscles let go and that tumbles on its own, `dies gibbed` blown to pieces. Which way and how
hard goes after it: `from rook` (thrown away from him), `toward door` or `toward 90`, `force 600` (units a
second the body leaves at; a running man does about 320), `up 30` (degrees off the floor, 20 without it).
So `knox dies ragdoll from rook force 700 up 35` is a rocket at his feet. With a force and no direction he falls
backward. Somebody running or in the air keeps that speed too. The dead do nothing more until
`knox appears`. In a recording people die as they did.

**What is shot**, a rocket or any effect sent `from` one place `to` another, can be given a name and followed:

```
camera ride behind shell 90 up 16 lively 0.7 lens 24
  cut to ride
  effect rocket from rook to knox via arch and pillar homing at speed 700 as shell
  0.15 before shell lands cut to blast
  0.15 before shell lands speed to 0.12
  when shell lands effect explosion at knox
  when shell lands knox dies gibbed from shell force 900
  0.2 after shell lands speed to 1 over 0.4
```

- **Its way**: straight; bent through marks with `via`; `homing` after someone who moves, wherever he goes (after
  its marks, when it has both; write his own walk above it); or `high 120`, thrown in an arc. Its nose, trail,
  light and sound go along the bend. It does not see walls: lay marks round them. Such
  paths are a film's only: in a game nothing flies so.
- **`as shell`** names it, once in a film. Cameras follow it, look at it and
  focus on it by that name, and somebody `dies ... from shell` is thrown the way it flew.
- The line that shoots it lasts until it lands, as any effect on its way; lines by `shell lands` begin where they say
  all the same, and with `meanwhile` the others go on too.
- **`when shell lands`**, `0.2 before`, `1 after`: counted in the fight's own seconds, so slow motion does not
  move the cut away from the blast.
- **`lively`** on a camera that follows (`behind shell 90 lively 0.7`, `ride follows shell behind 90 lively 1`):
  it swings round behind it, closes up and hangs back, leans into it and out again. 0 keeps its place, as
  every camera does that was not asked; 1 swings about, 2 at most. `ride lively 0.2 over 1` changes it and
  `ride lively off` ends it. It is smooth, never a shake, and a wall in the way draws it in.
- **In a recording** `shot rocket by ada on 4:16.2 as shell` finds the one in the air then (the nearest, by
  anybody, of any kind, where those are left out), and the same lines go by it.

**Which way they face.** Whoever walks, runs or jumps faces the way they go, and looks level. `turns to 90`
(degrees, or someone) turns the body, `turns ahead` back to the way it goes. `looks` turns the head and the
weapon: `looks at knox`, `looks up 20`, `looks left 40 down 10` (degrees off the body), `looks ahead`
straight again. A head turns 68 degrees to a side; past that, turn the body.

**The players of a recording** go where it was recorded, and a film may say where they face and look, with
the same lines: `ada turns ahead`, `ada looks up 15`, `ada looks at bo`. The whole figure and its weapon
turn, and the view too in `cut to eyes of ada`. `ada looks as recorded` gives it back; so does the next
scene. Whoever's recording does not say where they look (they never turn in all of it) faces the way
they go.

**Slow motion.** `speed to 0.25 over 0.3` slows what everyone DOES, in a recording's scene and in a staged
one: walks, jumps, animations, effects on their way. Words, titles, sounds, `wait` and the cameras go by
the film's own time, so a camera can go round someone hanging in the air. A line that waits for a slowed
walk waits as long as it then takes. The next scene is as fast as it was made.

**A camera** has two things, where it is and what it is aimed at, and each moves on its own:

| Line | On a film set |
| --- | --- |
| `pushes in 60`, `pulls back 60` | a dolly |
| `slides left 40`, `rises 80`, `sinks 80` | a track, a crane |
| `pans right 30`, `tilts up 10`, `rolls left 5` | the head turned |
| `lively 0.5`, `lively off` | swings about behind what it follows, or keeps still there |
| `orbits rook 180` | round someone |
| `moves to <place> via <place>` | travels its own way at its own pace, still aimed at whom it looks at |
| `follows rook behind 90 up 30 side 20` | keeps by someone; a wall between them brings it nearer |
| `looks at knox`, `looks at rook and knox` | aimed anew, over a time |
| `lens to 85`, `zooms to 2`, `fov to 40` | the lens |
| `dolly zooms to 0.4` | nearer while the lens widens: the one it looks at keeps their size and the room opens behind them (the "vertigo" shot) |
| `focuses on knox`, `aperture to 1.8` | what is sharp, and how little else is |
| `handheld 0.5`, `shakes 0.8 for 0.7` | a hand, a blast |

Each takes `over <t>`, and begins and ends gently unless it says `evenly` or `suddenly`. A long lens
wide open blurs what is before and behind; `aperture off` keeps everything sharp.

## A player's own movement

`rook acts lava.motion` has an actor do what a player did: a **movement** (`engine/movie/motion.hpp`), made of a
recording of somebody's controls ([input](input.md) § Your controls recorded) with `secli controls film run.controls run.ges`.
A recording of one's own, a stretch of a demo (`controls cut`) and a movement script's run (`controls_play <script> record=<name>`) all do.

| Words | What they do |
| --- | --- |
| `acts <file>` | where it was made; on a film's other map, where the actor is, with a warning |
| `acts <file> at <place> [facing <n>]` | begun there, turned; a mark's own `facing` counts too |
| `acts <file> here` | from where the actor stands, the way they face |
| `over <t>` | in another time |

The file is text, a line a moment: `0.31 800 790 -40 90 4 air` is the seconds, the place, the yaw, how far up they
look, and `air` (off the ground from here on), `fires`, or `leaps` (put there at once, a teleporter).

**How it is made.** A recording holds the hands picture by picture and the player's place and speed four times a
second. Between two of those the way follows the speeds at both ends. A fall falls by the game's gravity, which says when a
jump left the ground and when it came down, though neither is written. The view turns as the mouse did, its counts
held to the view at both ends, so no sensitivity is asked. Fire held down is a shot every 0.8 seconds (`--again`).
Nothing is simulated, so no game is needed for it and it is close, not the same bits.

**In the film** its steps on the ground are set on what ground there is, and a jump goes from one to the
other. Legs walk, run or stand by how fast it goes, and go on doing so through a jump at no more than their own
running pace; a figure with a jump animation of its own does that one in the air instead. It does not know how to crouch, and what is held is the film's own.

## Faces and limbs

```
  knox smiles 0.6 over 0.8
  knox eyes at rook
  knox raises left eyebrow 0.5
  knox frowns and squints 0.5 for 2
  knox face jaw 0.4
  knox bends left elbow 60 over 0.5
  rook head size 1.8
  knox relaxes over 1
```

| Words | What |
| --- | --- |
| `smiles`, `grins`, `smirks [left\|right]`, `frowns`, `looks angry\|sad\|scared\|surprised\|doubtful\|disgusted\|sleepy` | a mood: one at a time, the next takes its place. `and` mixes two: `looks sad 0.4 and surprised 0.6`. Eyes opened past half (`scared`, `surprised`, `face lid -1`) show real whites and irises, however dark they are painted |
| `squints`, `raises\|lowers an eyebrow\|left eyebrow\|right eyebrow\|eyebrows` | over any mood |
| `eyes at <who>`, `eyes left\|right\|up\|down [n]`, `eyes ahead` | the eyes alone; `looks at` turns the head. Turned well aside (past 0.5) the eyes are real ones with an iris; `winks` shows one of them beside the shut eye |
| `face [left\|right] <part> <n>` | one part: corner, wide, jaw, lip, lid, brow, knit, look, lift, puff |
| `blinks`, `winks [left\|right]`, `stares` | someone whose face the film directs also blinks of himself, but for one who stares |
| `bends left\|right <joint> <degrees> [sideways <n>] [twisted <n>]`, `bends neck\|waist ...`, `bends elbows ...` | over what the animation does; no further than such a joint goes |
| `head\|arms\|hands\|legs\|feet size <n>` | that many times as big |
| `relaxes` | all of it back |

Each takes how much (0 to 1, all the way without it), `over <t>` for how slowly it comes and `for <t>` to go back
after that long. Until then it stays, like a camera's zoom, and adds up with the rest, speech on top. Left is
his own left. It is a film's only: nobody's face or arm moves so in a game.

**How a face that was only painted can move** (`engine/face/face.hpp`): the front of the head is cut into small
triangles round the eyes and the mouth, and their corners slide over the model's own surface, so the paint goes
with the skin: a lid comes down over a painted eye, a painted mouth curves. Under open lips there are teeth. The model
itself is unchanged and its animations carry the face. Who wears a closed helmet has no face to move.

**How a limb bends** (`engine/ragdoll/posture.hpp`): by the same bones and skin as its dead body falls with.

## Pages, titles and transitions

A **page** is a scene with no world: words, pictures and the game's own figures over a colour or a
picture. It stands between scenes of any map or demo.

```
font poster fonts/poster.ttf
titles font poster colour gold
subtitles size 0.05

page "Opening" over 101c28
  rook shown at 0.76 0.52 size 0.8 turned 60 turning -12
  together
    rook plays run for 4
    title "The practice hall" at 0.32 0.42 size 0.085 comes sliding right goes fading for 4
    at 1 title "presents" at 0.32 0.56 font typewriter comes typing for 3
  end
page "At home" over black with black 1
  title "At home" size 0.16 font gothic comes growing 0.8 for 2.5
scene "The chase" from first 0:02 to 0:05 with dissolve 1
  cut to high
page "The end" with dissolve
  credits over 12
    "Directed by" "Rook"
    ""
    "Nobody was hurt."
  end
```

| Line | What |
| --- | --- |
| `page "<name>" [over <colour>` or `over picture <file>]` | Black without a word. A picture covers it |
| `<actor> shown at <across> <down> [size <s>] [turned <deg>] [turning <deg a second>]` | On a page: where in the picture, 0 to 1 each way, and how much of its height they fill. It plays its animations, holds and speaks as anywhere. Someone only pages show needs no `at` |
| `title "<row>" ["<row>" ...]` | Rows of words, on a page or over a scene |
| `picture <file>` | A `.png`, `.jpg` or `.tga`, see-through where it is |
| `credits over <t>` ... `end` | Rows that roll up: one in the middle, or a part and a name; `""` is a gap |

A title, a picture and credits take `at <across> <down>`, `size <share of the height>`, `font <name>`,
`colour <colour>`, `aligned left|right|middle`, and `comes` and `goes` with a way and its time: `fading`,
`sliding left|right|up|down`, `growing`, `typing`, `at once`. A colour is six digits (`e0d8c0`, with no
`#`: that begins a comment) or a name (`gold`); a word that is no colour is answered with them all.

**Fonts.** `font <name> <file>` is a TrueType file, or a picture of 16 x 16 letters as a classic game's
console has (a player's own charset); `font <name> game` is the game's own. The engine's charsets go by
their names with no line (`movie_has` lists them). A letter a font lacks (a charset has no å) is written
in the engine's font. `titles` and `subtitles` set the film's own for all of them.

**Transitions.** `with <how> [<t>]` at the end of a `scene` or `page` line is how it follows the one
before: `dissolve`, `black`, `white`, `flash`, `melt` (the old picture runs down in strips), `wipe left|right|up|down`;
without it, a cut. What is left stands still while a dissolve, a melt or a wipe runs, so it may be of
another map.

## Films cut from demos

```
demo final  final-dm3.ged
demo semi   semi-dm6.ged
player ada  "Ada"
camera high at 40 40 300 looks at ada lens 24
camera chase behind ada 110 up 26

scene "The quad" from final 4:12 to 4:20
  music theme.flac volume 0.7
  cut to chase
  on 4:17 speed to 0.25 over 0.3      # slow motion as the rocket lands
  on 4:18 cut to high
  on 4:19 speed to 1 over 0.2
scene "The same again" from final 4:16 to 4:19 at speed 0.5
  cut to eyes of ada
scene "Before it" from semi 1:02 to 1:09
  camera near at 200 180 60 looks at ada lens 85
  cut to near
```

A camera that follows or looks at a player never shakes: a wall draws it in gently and lets it out
gently, however the player runs and looks about. A player who dies and comes back somewhere else near
the end of a shot is not flown after, the shot stays where they fell; in the middle of a long one the
view cuts to them, as it does through a teleporter. The aim is eased over a quarter of a second, so
someone thrown by a blast can leave a long lens' picture: take a shorter one there.

A scene is any stretch of any demo, as short as wanted and as often as wanted, each time with other
cameras. It lasts exactly its stretch, slowed or hurried as its `speed` lines say. Recordings of
different maps may follow each other.

## Its look

`config night.cfg` above the scenes is for the whole film; in a scene, for that scene and over the
film's. `set gamma 0.7` is one setting. They are in force while the film plays or is saved, and
the player's own come back after it, however it ends; nothing is saved over them meanwhile, so a game
that dies in the middle has them as they were.

A film may be someone else's, so a config is read as a list of settings and never run. The
renderer's settings, the view's and the volumes are taken; a command, a bind, an alias, a password, a
server's or a name's setting is left out, and the console says which.

## Sound

Voices, sounds and music are `.wav`, `.flac`, `.ogg` or `.mp3` files, made in any program. The film may
say `theme.wav` where the folder has `theme.mp3`: a sound is found by its name with any of the four endings. A spoken line lasts as
long as its voice, and the speaker's mouth moves by its loudness; without a file it stays up for a
reader's time. The words are the subtitle (two lines at a time at most; `movie_save` writes them as
an `.srt` too). Voices are heard from who speaks but never lost by distance, sounds from their place,
music in stereo and lower while someone speaks. A file is looked for beside the film first, then
among the game's own.

## Playing one

| Command | |
| --- | --- |
| `movie_play <file> [time]`, `movie_stop`, `movie_list` | from the game's `movies` folder, or by path |
| `movie_pause`, `movie_seek 2:05`, `movie_seek -5`, `movie_speed 0.25` | |
| `movie_where` | the time, the shot, and where the camera is as a film writes it |
| `movie_scene <scene> [once]` | one scene over and over, by its name or number, while its lines are changed; `all`: the whole film again |
| `movie_still`, `movie_sheet`, `movie_has` | § Looking at it |
| `movie_trace` | § What looks wrong |
| `movie_map` | § From above |
| `movie_save <file> [upload, editor or prores] [size] [from] [to] [scene <scene>]` | § Saving it |
| `movie_pack <file>` | § One file to pass on |

| `movie_then <command>` | once all that was asked for is done, for a script: `movie_then quit`. Sheets, traces, maps, lists and saves asked for in a row are made one after the other |

Outside the game: `ge movie guide|check|show|pack`. Films do not play on a server someone else runs or
under a competition's rules.

## Looking at it

Pictures go in `movies/stills`, none over another.

- `movie_still` keeps the picture as it is now, `movie_still 0:12.4 4k` one of another time and size,
  `movie_still night 0:12.4 4k` one of a film that is not playing.
- `movie_sheet scene 2` puts twelve pictures of a scene on one, evenly spread, each with its scene,
  time, camera and lens under it; a number says how many. `movie_sheet scene 2 cuts` takes one as each
  shot begins (once it has faded in) and as each camera move is done, `movie_sheet` the same of the whole film.
- `movie_has night` lists what the game has for a film: its figures with their animations and whether their faces move, effects,
  things to hold, fonts, maps, models, sounds, and for each recording who is in it, when each life began
  and ended, and what happened when. `movie_has night quad` keeps the lines with a word.
- `movie_save night rough scene 2` is a small quick video of one scene.

Each takes a film by name too, plays none of it and ends: `movie_sheet night cuts`.

## From above

`movie_map night` draws the film on its map, one picture a scene and one of the whole film, in
`movies/maps`; `scene 2` takes one. A scene of more than six shots also gets pictures of a few shots each.
Nothing is played or saved for it. On each:

- everyone's way in a colour of their own, the one a `skin` or `colours` of theirs names, a ring where they begin, an arrow where they end up; the
  recording's players the film doesn't name are thinner; shots and what else moves on its own, thin
  and orange;
- the camera's way in gold, numbered by the shot, with a wedge for where it looks and how much it
  sees, which stops at a wall;
- the film's time along every line, the same round times on all of them, so one sees who is where when;
- effects and shots fired as stars, a recording's events in the list beside the map;
- **from the side** under it when the camera or anyone goes more than 40 units up or down: the same
  lines over the floors, along the way people go in the air, for a jump, a lift or someone met up there.

The numbers along the edges are the map's own, as `at` has them in the film's file. A line breaks at
a cut in the recording, a teleporter or a new life.

## What looks wrong

`movie_trace night` goes through a film without drawing or saving it and says what a viewer would
stumble over, with the time and who it is. `scene 2`, or a time from and to, takes less of it.

```
540 pictures, 4 models: 2 things look wrong.
0:09.25 to 0:09.62  above shakes: 22 changes in 0.38 s, up to 78.0 units and 97.0 degrees a picture
0:15.10 to 0:15.60  Ada slides at 310 units a second on one frame in run
Picture by picture: movies/traces/night.tsv
```

| It says | What to do |
| --- | --- |
| `shakes`, `jerks` | The camera's own; the engine keeps one it steadies smooth, so tell its maker, with the file |
| `whips round` | Someone passes close by the lens: stand it farther off, or cut before |
| `stands in a wall`, `is pressed by a wall` | Give the camera another place, or `behind` a shorter distance |
| `is hidden from above by a wall` | The camera looks at them and a wall stands between for a second or more: another place for it, or cut later |
| `leaps`, `whirls` | An actor put somewhere else in view: cut first |
| `goes by fits and starts` | A missile is drawn where the recording last said, not evenly between: the game's to mend |
| `does not keep its trail`, `swings its flame` | The trail or flame is placed by another clock than its missile: the game's to mend |
| `never turns` | The recording does not say where they look: `<player> turns ahead`, or say where with `turns to` and `looks` |
| `dies from rook, but the shot passes 74 units from knox` | The line that fires aims elsewhere: `rook fires at knox`. Said as the film starts too, and when rook shot nothing |
| `speaks outside the upright picture` | The wide picture shows them and this one does not: `only upright cut to` a camera on them |
| `slides`, `skips`, `goes back`, `is gone for` | The model or the recording, not the film: show another moment of it |

A death `from` someone is held against what they fired in the second before it, longer for a rocket's way.
A rocket, a grenade or an explosion is near enough within 120 units, and an `effect` counts as a shot.

What the film asks for is not named: its cuts, `shakes`, `handheld`, a move that is `suddenly`. The
file has a row for the camera and one for every model, 60 times a second: place, turn, how far each
went and turned since the picture before and how much that changed (`step`, `turn`, `change`), the
animation, its frame and the one it blends from, and for the camera its lens, focus, aperture and how
much of its distance the walls leave it (`open`).

## Saving it

A film is saved picture by picture at its own rate, however long each takes to draw: none is dropped.

**`upload`** (as it is without a word): one `.mp4` to send to anyone or put on a video site as it is.
A key picture every half second, the index first, no fragments and no edit list, the subtitles in the
picture. `movie_save night 4k60`. What codes it is the system's, since only it may make H.264 and AAC:

| | Pictures and sound | Opens on |
| --- | --- | --- |
| macOS, Windows | H.264, AAC at 320 and 192 kbit/s | every phone, site and player |
| Linux | AV1, Opus at 384 kbit/s (H.264 by a graphics card that has it) | video sites, browsers, newer phones |

The save says so when its film is not of the first kind. Another program makes one that is:
`ffmpeg -i night.mp4 -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac -b:a 320k -movflags +faststart night-phone.mp4`.

**`upright`**, or any size higher than it is wide, is the film for Instagram, TikTok and YouTube Shorts: 1080 x 1920, 60 a
second. It is drawn so, not cut out (`capture/phone.hpp`, which a demo saved upright asks too):

- **The camera is turned on its side.** What was 1080 high is 1080 wide, so people keep their size in pixels; the
  sides go and there is more above and below. `lens 35` is still that lens, so what is out of focus stays so. Two or more a camera
  `looks at` are kept in by a wider lens, at most twice as wide.
- **Words** are sized by the width, shrunk to fit and then broken into rows, and keep out of the top 14%, the lower 35%,
  and, for subtitles, 18% at each side: the widest of what Meta and Google publish for their own upright videos.
- Credits in two columns stand one under the other, so their letters keep their size.
- **`only upright <line>` and `only wide <line>`** in the film are for one shape: a camera, a cut, a title, a setting. One script gives both
  films. `ge movie check` reads both, and a pack has the files of both.
- `movie_play`, `movie_still`, `movie_sheet` and `movie_trace` take the word `upright`. The trace also names someone who speaks where
  only the wide picture shows them.

What the sites take (January 2027): YouTube a Short up to 3 minutes, upright or square; TikTok H.264 best, 23 to 60 pictures a second,
3 minutes from every account and up to 10 from some; Instagram H.264 or HEVC with AAC, at most 60 a second and 25 Mbit/s, 3 seconds to
15 minutes, the index first and no edit list. AV1 with Opus, which Linux makes, is not on Instagram's or TikTok's list: the save ends with the
`ffmpeg` line that makes one they take.

**`editor`**: a lossless `.mov` for Final Cut Pro, DaVinci Resolve or Premiere Pro. Every pixel is
kept as it was drawn (QuickTime's Animation codec, 8-bit RGB, every picture a key picture), the sound
is uncompressed 24-bit in three tracks (Voices, Effects, Music), and the subtitles are left out of the
picture and written beside it as an `.srt`. Nothing can be told from the picture that was drawn, for
a film that will be worked on for long. It is large, at most:

| | 30 a second | 60 a second |
| --- | --- | --- |
| 1920 x 1080 | 11 GB a minute | 22 GB a minute |
| 3840 x 2160 | 45 GB a minute | 90 GB a minute |

**On a Mac, take `prores4444` instead.** The lossless film does not open in macOS itself: QuickTime
Player and Quick Look have no decoder for the Animation codec (tried on macOS 26.6; the system answers
that it cannot decode it), and the save says so. Apple's list for Final Cut Pro and Blackmagic's for
DaVinci Resolve name the codec, but importing it there has not been tried. The file is whole, and other
programs read it: `ffmpeg -i night.mov -c:v prores_ks -profile:v 4444 -c:a copy -map 0 night-4444.mov`.

**`prores4444`, `prores` and `prores422`**, on a Mac: the same `.mov` with Apple ProRes pictures, made by
the system's own encoder, and they play everywhere on a Mac. `prores4444` keeps the colours as sharp as
the light and comes within rounding of the lossless film (75 dB in the lab's film), `prores` is 422 HQ,
and `prores422` is smaller again (both 46 dB, nothing the eye finds missing). A detailed film is four to
ten times smaller than the lossless one can be; a plain one may be larger. About:

| | 1080p30 | 1080p60 | 4K60 |
| --- | --- | --- | --- |
| `prores422` | 1.1 GB a minute | 2.2 | 8.8 |
| `prores` (422 HQ) | 1.7 | 3.3 | 13 |
| `prores4444` | 2.5 | 5 | 20 |

ProRes encoders are Apple's to license (its public description, SMPTE RDD 36, speaks of encoder
licensees), so the engine has none of its own: on Windows and Linux the command says so and offers the
lossless film.

The save is refused at once when the disk has no room for it.

**On a hub.** Put the film itself (`night.gesz`, or `night.ges` with its files) in the folder the hub's
`hub_movies` names: a visitor is sent the whole pack and the game draws it in the page
([`hub.md`](hub.md) § Movies). A video beside it is for devices that cannot draw it; its `-phone.mp4` goes there too.

## One file to pass on

`movie_pack night` writes `night.gesz`: the film with its voices, music, models, configs and recordings,
an ordinary zip. It plays by its name like a `.ges`. What the film names that is not in its folder
is the game's own and is left out: whoever plays it has the game. A `.wav` is packed as a `.flac` of the
same name when that is smaller: the same sound to the last bit, often at half the size.

The pack begins with `files.sha256`, a list of its files with the SHA-256 of each. `movie_play` and `ge
movie check` hold the pack to it and name each file that is damaged or missing; the film still plays with what is
there. The list is plain text in the form every checksum tool knows, so `sha256sum -c files.sha256` (on a
Mac `shasum -a 256 -c files.sha256`) checks an unpacked film too:

```
# ge-film 1
<sha256>  night.ges
<sha256>  voices/hm.wav
# own <sha256>  maps/dm3.bsp
```

An `# own` line is a file of the game's the film was made with and does not bring: what it names and has
not beside it, and its maps when the game says which they are (`MovieHost::plays_on`). Whoever plays the film
with another version of one is told so as it starts. Only a pack made in the game has these lines: `ge movie
pack` has no game to read. A line beginning with `#` that a reader does not know is passed over
(`pack_list.hpp`). A pack made before there was a list plays as before.

## Guests from other games

A film made in a classic game can use the people, monsters, weapons and effects of every other game whose files
are on the computer, on any of the played game's maps and in the same scene:

```ges
game quake3
map q3dm7
actor sarge  figure sarge holds rocketlauncher at 400 -796 -130
actor ranger figure quake:player colours 4 13 holds rocketlauncher at 336 -806 -140
actor marine figure quake2:player skin male/grunt holds railgun at 464 -806 -120
actor chthon figure chthon scale 1.7 at 400 -1060 -400 hidden
```

- **The name**: the game and its own name for it, `quake:player`, `quake2:tank`, `quake3:sarge`, `wolfenstein:axis_medic`. Where no game before
  it has the same name the game can be left out (`chthon`). `movie_has <film> figures` lists them all.
- **The size**: each at its own game's size; `scale` makes one larger or smaller.
- **What it holds** is its own game's weapon of that name, and what it fires flies, sounds and bursts as that weapon's.
  Where it lands, the map's game shows the blast.
- **Another game's effect**: `effect quake2:bolt from gate to door`.
- **Deaths**: limp and gibbed as at home (§ The directions), on the map the film is on.
- A game whose files are not there lends nobody, and a film that names them says which name is unknown.

## How it works

`read_script` (script.hpp) → `make_plan` (plan.hpp: every line on the clock) → `moment_at(plan, t)`
(moment.hpp: every figure, the camera, the lens, the words at `t`). Nothing is kept between two
moments, so any time looks the same whether played to, sought or come to backwards; the lab `movie`
holds it to that. Around it: footage.hpp (recordings and a scene's clock over them), look.hpp,
soundtrack.hpp, words.hpp, page.hpp (pages, titles, transitions), art.hpp (fonts and pictures), film.hpp (saving), pack.hpp, deck.hpp (the console).

## What a game hands in

One `MovieDeck` (deck.hpp) with a `MovieHost`, asked once a picture:

1. **`refuses`**: a player's words when joined to a server someone else runs, or under a
   competition's rules; "" else.
2. **`stage`**: called until it says ready. Load the film's `map` (none for a film of recordings
   alone) with no player, no monsters thinking and no status bar, and fill the `Stage` (stage.hpp):
   the axes and the unit; the `figures` with their animations named (from the model's own frame names:
   `stand`, `run`, `pain1`), lengths, a walk's and a run's stride, the height of the eyes; `effects` with
   how long each lasts; `things` a figure can hold; `maps`, `models` and `sounds` a film may name;
   `stand` (a body dropped to the floor), `way` (the bots' way finder) and `clear` (a trace through the
   map it is asked about: a recording's, whatever was drawn last, or the film's own); `footage`, which
   reads a recording through once and gives every player's place, view and whether they are alive, 20
   times a second or more, and the recording's `events` in words ("Ada killed Bo with a rocket in the
   air"), as `movie_has` lists them. `Footage::flights` are its rockets, grenades and bolts: each one's kind
   in a player's word, who shot it, and where it was at every time it was seen, the last where it burst.
3. **Draw a `Moment`** in place of its own view when `frame(dt)` returns one: the actors by their
   clips (`legs`, `upper`, mixed with the last by its share), what each holds, `under` (the effects by
   their age, shots with their nose along `Under::vel`, the map's own things), the camera (`pose`, whose fov is vertical), `blur` and the
   focus distance into the depth of field, then `MovieDeck::draw`.
   A **page** (`Moment::page`) is the same with no world: its `actors` drawn from the moment's camera
   with an even light over the page's colour (or its picture, `MovieDeck::art`); one with nobody on it is
   never asked for in a save, and in the window `MovieDeck::draw` fills it.
4. **A recording's scene** (`Moment::source`): the recording read to `at_s`, forward or back, at
   `speed`, on whatever map it is; its own free or following view replaced by the moment's camera, or
   by the player `eyes` with their weapon and no status bar.
   `Moment::faced` names the recording's players whom the film turns (`ada looks up 20`): draw them by
   its `yaw` and `pitch`, body, weapon and view, in place of what was read, and say so in `drawn`. A
   recording gives `Taken::yaw` and `pitch` of everyone, whoever recorded it too. A staged figure's
   `ActorMoment::look_yaw` and `look_pitch` turn its head, and its upper body with the weapon where
   those are apart.
   In a staged scene `Moment::world_s` and `pace` are the world's clock and how fast it runs: what the
   game keeps going itself (trails, smoke, falling pieces) goes by it, as `Under::age_s` and
   `ActorMoment::vel` already do. `Stage::gravity` and `Figure::air` are for its jumps.
   What flies has its whole way from its first moment: `Under::what->flight.at(age)` is where it was at any
   age, so a trail, a light and a sound follow the bend, the same whichever way the moment was come to.
   Deaths: `Figure::deaths` names a figure's death animations, `limp` and `gibs` say whether the game can draw
   those. `ActorMoment::dead` is set from then on: with `limp` or `gibbed` the game draws the body or the pieces
   itself, `dead_s` of the world's seconds after they left `dead->pos` at `dead->vel` in the pose of `legs`,
   the same whichever way that moment was come to (worked out from the death at a fixed step, kept
   between pictures that follow each other). `ActorTrack::deaths` are all of them, for their noise.
   Faces and limbs: say `Figure::face` of a figure whose face it has marks for and `Figure::limbs` of one it has a
   skeleton for. Then a figure with `ActorMoment::limbs` is its frame through `ragdoll::bend_body` first, and its
   head that frame through `face::bend` (when the expression changed) and `face::pose` (each picture), with
   `ActorMoment::face`: speech is already in it, so `mouth` is for a figure without one. `Moment::made` is the same for the
   players of a recording. One near the camera is enough: past a few metres nobody sees a smile, and the model
   as it is costs nothing. The marks (`face::Marks`) are seven points on the model at rest; the lab `face` shows
   them and what each word does with them.
5. **`hooks`** for saving: `draw` the same into a picture of any size, `sounds` for the recording's and
   the effects' own noise between two times, `read` for a sound file of the game's.
6. **`ready` and `keep`**: `Moment::next` names the next recording and `next_in_s` how soon: load its map
   meanwhile and answer `ready` when it can be drawn, and the film waits on what is up instead of
   stopping. `unfinished` says what of a moment's picture is not final yet (textures still being
   enhanced on a first run): a still, a sheet and a saved film wait for it. `keep` reads back the last picture shown, for a dissolve. `hooks.letters` lends the game's
   console letters, `Stage::tall` says how tall a model stands.
7. **`allows`** when it has more settings of the picture than the engine knows; `left` to come back.
8. **`drawn`** for `movie_trace`: every model it would draw in a moment, with its place, turn,
   animation and frames (`Drawn`, trace.hpp), nothing drawn. A missile says too where its flame
   or smoke starts and points (`tail`), as the renderer was told. A name stays with one thing; what another
   thing carries (a torso, a weapon) says so. Asked in rising time, 60 a second.
9. **`above`** for `movie_map`: the map from above as `overview::Picture` (engine/overview), for the
   part `MapAsk` names or more; floors over its `hi[2]` left out, or a roof hides the scene; `roof` filled, for
   the side view. Asked once `ready` said yes to a moment on that map. Without it: a grid.
10. **`plays_on`** for `movie_pack`: the names of the game's own files the film plays on (the map it names,
   the maps of its recordings), which `hooks.read` opens; their checksums go in the pack.
11. **Guests** for other games' films (Shooter's Edge's `client/movie/film_guests.hpp`): nothing where its figures are
    one model each. A game whose figures are several models hands in `FilmCast::lend`, which says how one is put together
    away from home; a game whose files name a thing another game has too is read by its own search path (`guest_file`).
    Each of its `FilmFigure`s says its box (`lo`, `hi`) where it is not a player's: a title page is sized by it.
