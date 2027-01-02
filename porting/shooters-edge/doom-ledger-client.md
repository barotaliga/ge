# Doom ledger: files, map, picture, sound, settings and recordings

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is a game of its own on the same kit; the original's source is one program for both, so its items are here too.

This half: everything around the rules: the archive, the map as read and as turned into 3D, the picture at quality 0, sound and music, settings, keys, the command line, the clock and recordings.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `doom` for `games/shooters_edge/games/doom/`, `doom2` for `games/shooters_edge/games/doom2/`, `module` for a row each of the two games' modules fills in for itself); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 143 (106 at rank 1, 37 at rank 2, 0 at rank 3).

## Shared pieces built first

Other games use them too, so they are not in `kits/gen1` (the owner, 2027-01-02).

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| engine.mask | a picture of palette numbers with holes | a mask beside the numbers, so a picture needs no colour given up for see-through | engine | M61ag | done | rank 1; `render/palette_frame.hpp`, `render/palette_light.hpp` |
| engine.palette | surfaces and sprites coloured through a light table | a picture of palette numbers drawn by a table row for each pixel; the game gives the row by light and distance | engine | M61ag | done | rank 1; `render/palette_frame.hpp`, `render/palette_light.hpp` |
| engine.runs | runs of pictures in a game's own ticks | frames, each held a number of ticks, looping, stopping or going on to another run; for walls, floors, sprites and the hand | engine | M61ah | done | rank 1; `render/low_stage.hpp`, `loop/picture_run.hpp`, `ui/melt.hpp` |
| engine.turns | angles as whole numbers | a full turn is 32 bits and wraps; to and from radians | engine | M61ai | done | rank 1; `core/fixed_point.hpp` |
| engine.typed | typed words | a word typed during play is told to the game, with the characters after it when it asks for some | engine | M61aj | missing | rank 2; the cheats (`cheat.*`) use it |
| snd.numbers | its numbers for the engine's sound rules | full and silent distances, the floor on map 8, sides, voices, pitch ranges and which sound gives way | gen1 | M61p | missing | rank 1 |
| pic.numbers | its numbers for the engine's low stage | 320 by 200, its shape, and when columns are doubled | gen1 | M61i | missing | rank 1 |
| frame.wipe.when | when the screen melts, and where each strip starts | between kinds of screen; the starts come from the game's own chance | gen1 | M61o | missing | rank 1 |

## The archive and its lumps (`file.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| file.iwad | the game archive | a header that says game archive or patch archive, a count and the place of a directory; each entry is a place, a size and a name of 8 letters, upper case, padded with zeros | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.pwad | a patch archive added with `-file` | its entries are added after the game's; a name is looked up from the end, so the last one wins | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.order | the order of entries matters | a map's ten lumps follow its name marker; sprites and flats lie between start and end markers; a marker holds no bytes; names may repeat | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.damage | a damaged archive | a directory past the end, a size past the end or a wrong header is refused with what is wrong and where (the original stops with a short line) | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.single | one loose lump given as a file | a file that is no archive is taken as one lump named after the file | module | M61r | missing | rank 1; rank 3 in use, small enough to come with the reader; the engine reads archives only (M61d) |
| file.reload | a file marked for reading again at each map | a level builder's help: the archive is read again at each level start | none | none | not-taken | our design: the map is opened anew when it changes |
| file.playpal | 14 palettes of 256 colours | 0 normal, 1 to 8 red when hurt, 9 to 12 gold at a pickup, 13 green in the radiation suit | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.colormap | 34 tables of 256 colours | 0 to 31 from full light to dark, 32 the grey inverse of invulnerability, 33 all black | engine | M61d | done | rank 1; `vfs/lumps.hpp`, `vfs/palette.hpp` |
| file.patch | a picture in columns | width, height, two offsets, then a place for each column; a column is runs of pixels, each with its top row, so gaps are see-through | gen1 | M61g | done | rank 1; `gen1/picture.hpp` |
| file.flat | a floor or ceiling picture | 64 by 64 colours with no header, found by its place between the flat markers | gen1 | M61g | done | rank 1; `gen1/picture.hpp` |
| file.pnames | the list of wall patches | names that wall textures point into by number | gen1 | M61g | done | rank 1; `gen1/texture.hpp` |
| file.texture1 | wall textures | a name, a size and the patches it is made of with their places; `TEXTURE2` adds more in the full game | gen1 | M61g | done | rank 1; `gen1/texture.hpp` |
| file.texture.missing | a wall texture that lacks a patch | the original stops at start, naming the texture | gen1 | M61g | done | rank 1; `build_texture` names the picture and the patch; ours says which archive lacks it and what to do |
| file.sprite | sprites by name | four letters, a frame letter and a side digit 0 to 8; a second frame and side on the same lump means drawn mirrored | gen1 | M61i | missing | rank 1; only the lump names read; the set of frames and sides is the engine's (M61af) |
| file.sprite.check | sprite sets checked | a frame with some sides missing, or both one side and eight, stops the original with a line | gen1 | M61i | missing | rank 1; only the lump names read; the set of frames and sides is the engine's (M61af) |
| file.sound | a sound effect lump | `DS` and its name: a small header, a rate (11025), a count and 8-bit samples; `DP` lumps are the speaker's | gen1 | M61g | done | rank 1; `gen1/sound.hpp` |
| file.music | a song lump | `D_` and its name, in the short form of MIDI the game ships | engine | M61e | done | rank 1; `engine/audio`, lab `music-fm` |
| file.genmidi | the FM instruments | `GENMIDI` holds 175 instruments for the sound card's FM voices | engine | M61e | done | rank 1; `engine/audio`, lab `music-fm` |
| file.demo | a recording lump | `DEMO1` to `DEMO4` | module | M61t | missing | rank 2 |
| file.endoom | the closing text screen | `ENDOOM`, 80 by 25 coloured letters shown by the DOS game as it quits (not by this source) | module | M61t | missing | rank 2 |
| file.maps | a map's ten lumps | things, lines, sides, corners, wall pieces, rooms' pieces, the tree, rooms, the sight table, the grid | gen1 | M61g | done | rank 1; `gen1/read_map.hpp` |
| file.check | every count and number checked | a map lump whose size or whose numbers do not fit is refused with the lump, the record and the field (the original trusts them) | gen1 | M61g | done | rank 1; `gen1/read_map.cpp`; a two-sided flag with no back side is mended and listed |
| file.install | which game an install is | told by the archive's file name: `doom1` shareware, `doom` registered, `doomu` four episodes, `doom2`, `plutonia`, `tnt`, `doom2f` French; ours looks inside as well (`E4M1`, `MAP01`) | module | M61f | missing | rank 1 |
| file.install.find | the install is found | the folders the stores use, a folder the player names, and the shareware archive | classic | M61f | missing | rank 1 |
| file.install.order | which wins when several are there | French Doom II, Doom II, Plutonia, TNT, four episodes, registered, shareware | module | M61f | missing | rank 1 |
| file.install.modified | a changed game told | adding a file prints a notice that the game is modified and waits for a key | module | M61f | missing | rank 1; ours prints the line and goes on |
| file.shareware.file | shareware refuses `-file` | the original stops with a line that asks the player to register; the registered game also checks that the archive is really registered | none | none | not-taken | our design: free levels may be opened on any archive that has what they use |
| file.freedoom | Freedoom's two archives | free archives of the same form, for the tests and for a player with no copy | module | M61f | missing | rank 1 |
| file.content | the content row | name, folders, archives, load order, limits, the words a player reads | classic | M61f | missing | rank 1 |

## The map as rooms and lines (`map.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| map.read | the map read into one checked view | corners, lines with a front and a back side, rooms with two heights, two pictures, a light, a kind and a tag | gen1 | M61g | done | rank 1; `sectors/form.hpp`, `gen1/map.hpp` |
| map.names | map names | `E1M1` to `E4M9`, `MAP01` to `MAP32` | module | M61f | missing | rank 1 |
| map.pegging | where a wall's picture starts | the flags that hang it from the top or from the floor, and the side's two shifts | gen1 | M61g | done | rank 1; `gen1/wall.hpp`, `sectors/form.hpp` |
| map.lineflags | line flags | blocks, blocks monsters, two sided, upper from the top, lower from the bottom, secret, stops sound, never on the map, always on the map | gen1 | M61g | done | rank 1; `sectors/form.hpp` |
| map.thingflags | thing flags | easy, medium, hard, waits without hearing, only in net games | gen1 | M61g | done | rank 1; `gen1/map.hpp` |
| map.grid | the grid of blocks | 128 units a block, the lines that touch each block; used by movement, shots and use | gen1 | M61g | done | rank 1; `grid_lines`, the leading 0 kept |
| map.reject | the sight table | one bit for a pair of rooms that can never see each other; asked before the sight line is walked | gen1 | M61g | done | rank 1; `never_sees` |
| map.groups | each room's lines, box and sound middle | the middle of the box is where its doors sound from | gen1 | M61g | done | rank 1; `room_lines`, `RoomLines` |
| map.convert.solids | rooms turned into real 3D | each room is a hole between a floor solid and a ceiling solid, cut by the tree's pieces; the outside is filled and the map is sealed | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.movers | tagged rooms turned into moving solids | a room that can move has its floor or its ceiling as a solid of its own; the sector machine says where it is | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.faces | every wall piece as a face | upper, lower and middle parts with their picture, shifts and pegging, so quality 0 draws the same texels | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.middle | see-through middle pictures | bars and grates hang once at their height and do not stop bodies unless the line blocks | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.sky | the sky | a ceiling with the sky's picture becomes sky; two sky rooms beside each other draw no upper wall between them | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.tricks | map makers' tricks | missing walls, rooms inside themselves, self-referencing rooms and holes that flood with the floor's picture: read, listed for each map and drawn as the original draws them | gen1 | M61h | missing | rank 1 |
| map.convert.hulls | bodies' sizes | clip hulls for Quake's three sizes beside the lines Doom's own movement reads | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.liquids | nukage, water, blood and lava | flat floors in the original; above quality 0 they may move and shine, and never change where a body stands | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.light | light by room | each room's one level; above quality 0 the map compiler's light with lamps told from pictures and things | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.cache | converted once | kept in the player's cache by the archive's sum and the converter's number; never written anywhere else | classic | M61h | missing | rank 1 |
| map.convert.sight | what sees what | the sight sets of the 3D map come from the compiler; the sight table still answers for Doom's monsters | sectors | M61h | missing | rank 1; from the neutral form (M61al) |
| map.convert.all | every shipped map converts | all maps of the player's archive and of Freedoom, with a list of what was mended | gen1 | M61h | missing | rank 1 |

## The picture at quality 0 (`pic.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| pic.size | 320 by 200 shown four to three | the picture is drawn at 320 by 200 and shown as a monitor showed it, 200 lines as tall as 240 | engine | M61ah | done | rank 1; the game hands in its numbers; `render/low_stage.hpp`, `loop/picture_run.hpp`, `ui/melt.hpp` |
| pic.fov | a 90 degree view | the view's width is 90 degrees whatever its size on screen | gen1 | M61i | missing | rank 1 |
| pic.viewsize | the view's size | 3 to 11: a window 32 pixels wider a step with a border round it, 10 the whole width over the bar, 11 the whole screen | classic | M61i | missing | rank 1; `viewsize` is in `classic/app/look.hpp`; its steps and border picture handed in |
| pic.border | the border round a small view | tiled with a floor picture (another in Doom II) with eight frame pieces | classic | M61i | missing | rank 1; `viewsize` is in `classic/app/look.hpp`; its steps and border picture handed in |
| pic.detail | low detail | each column drawn twice as wide | engine | M61ah | done | rank 1; the game hands in its numbers; `render/low_stage.hpp`, `loop/picture_run.hpp`, `ui/melt.hpp` |
| pic.walls | walls by columns | upper, lower and middle texture with its pegging, repeated by the picture's height up to 128; a picture whose height is not 128 repeats with a seam, as the original does | gen1 | M61i | missing | rank 1 |
| pic.masks | see-through middle walls | drawn after the solid world and among the sprites by distance | gen1 | M61i | missing | rank 1 |
| pic.width | a wall picture's width | repeats at the largest power of two that fits its width | gen1 | M61i | missing | rank 1 |
| pic.flats | floors and ceilings | 64 by 64 to the map's own grid, never turned | gen1 | M61i | missing | rank 1 |
| pic.light | 16 light bands | a room's level by steps of 16, plus the gun's flash, minus the distance, picks one of 32 tables | gen1 | M61i | missing | rank 1 |
| pic.light.axis | walls shaded by direction | a wall along one axis one band darker, along the other one band lighter | gen1 | M61i | missing | rank 1 |
| pic.fixedmap | one table for the whole view | the grey inverse of invulnerability and the full light of the visor | engine | M61ag | done | rank 1; the game says which table or palette, and when; `render/palette_frame.hpp`, `render/palette_light.hpp` |
| pic.sky | the sky | a picture 256 wide four times round, always at full light, its row 100 on the horizon; it does not move with height | gen1 | M61i | missing | rank 1 |
| pic.sky.which | which sky | by episode, and by map number in Doom II | module | M61i | missing | rank 1 |
| pic.sprites | sprites | stand upright and turn to the eye round the up axis; one picture or eight sides picked by where the eye stands | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.sprites.light | a sprite's light | its room's band at its distance; a frame marked bright has full light | gen1 | M61i | missing | rank 1 |
| pic.sprites.clip | sprites cut by walls | nearest wall pieces cut a sprite column by column; feet can sink in a floor step exactly as the original shows | gen1 | M61i | missing | rank 1; the engine cuts by depth; this is the original's exact rule at quality 0 |
| pic.sprites.sort | far ones first | by distance, none nearer than four units | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.fuzz | the shadow look | a body with partial invisibility draws as the picture behind it, shifted up or down a row by a list of 50 and darkened | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.translate | four players' colours | the green range of the figure turned to grey, brown or red | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.hand | the weapon in the hand | a flat picture low in the view, drawn last, lit by the room or full light for its flash | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.hand.fuzz | the weapon while invisible | the same shadow look, blinking back as it runs out | engine | M61af | done | rank 1; the game hands in its frames, sides, places and colours; `render/sprites.hpp`, `render/sprite_set.hpp` |
| pic.tint | the palette's tints | hurt, pickup and suit change the whole screen's palette | engine | M61ag | done | rank 1; the game says which table or palette, and when; `render/palette_frame.hpp`, `render/palette_light.hpp` |
| pic.gamma | five brightness steps | F11 walks 0 to 4 with a message for each | classic | M61r | missing | rank 2; the shared brightness setting; its five steps and words handed in |
| pic.anim.flats | floors that move | 9 runs of pictures (nukage, water, lava, blood, rocks, slime), 8 tics a picture | gen1 | M61i | missing | rank 1 |
| pic.anim.walls | walls that move | 13 runs (blood, fire, falls, fountains, the brain's wall), 8 tics a picture | gen1 | M61i | missing | rank 1 |
| pic.scroll | a wall that slides | one kind of line moves its picture one pixel a tic to the left | sectors | M61k | missing | rank 1; on the neutral form (M61al) |
| pic.limits | the original's drawing limits | 128 floor areas, 256 wall pieces, 128 sprites: past them it stops or drops things | none | none | not-taken | our design: nothing is dropped; no shipped map passes the limits in play |
| pic.drones | side screens | extra machines in a net game show the view turned left or right | none | none | not-taken | our design: one window; a multi-view is the engine's |
| pic.match | the pixel check | spots on E1M1 in both programs at 320 by 200, pixel by pixel, in the picture lab | module | M61i | missing | rank 1 |
| pic.vidref | the picture as the software drew it, and as a graphics card would | `vid_ref soft` is the original; `gl` is the same scene with smooth light, as the other games have it | classic | M61i | missing | rank 1 |

## Sound and music (`snd.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| snd.table | the sound list | 108 effects, each with a file name, a priority and whether its pitch wanders; the chaingun uses the pistol's | gen1 | M61p | missing | rank 1 |
| snd.channels | three sounds at a time | `snd_channels` 3 by default; a new sound takes an idle voice, else the least important one, else is not heard | engine | M61ak | done | rank 1; `r_look` decides: the original's three, or the engine's count; on `engine/audio/channels.hpp`; the game hands in its numbers (`snd.numbers`); `audio/channels.hpp` |
| snd.origin | one sound from one thing | a thing's new sound ends its last one | engine | M61ak | done | rank 1; on `engine/audio/channels.hpp`; the game hands in its numbers (`snd.numbers`); `audio/channels.hpp` |
| snd.distance | loudness by distance | full to 160 units, silent at 1200; on map 8 of an episode never below a floor | engine | M61ak | done | rank 1; on `engine/audio/channels.hpp`; the game hands in its numbers (`snd.numbers`); `audio/channels.hpp` |
| snd.stereo | left and right | by the angle to the sound, never wholly on one side; the player's own sounds are in the middle | engine | M61ak | done | rank 1; on `engine/audio/channels.hpp`; the game hands in its numbers (`snd.numbers`); `audio/channels.hpp` |
| snd.pitch | pitch wanders | a little for most sounds, less for the saw, none for the item and chat sounds | engine | M61ak | done | rank 1; on `engine/audio/channels.hpp`; the game hands in its numbers (`snd.numbers`); `audio/channels.hpp` |
| snd.volume | 16 steps of loudness | one for effects, one for music; both told to the card | classic | M61p | missing | rank 1 |
| snd.pausing | pause stops the music | and it goes on where it was | classic | M61p | missing | rank 1 |
| snd.ambient | sounds from rooms | doors, lifts and switches sound from the middle of their room | sectors | M61p | missing | rank 1; on the neutral form (M61al) |
| snd.music.mus | songs in the game's short form | events for 15 voices and the drums at 140 ticks a second | engine | M61e | done | rank 1; `engine/audio`, lab `music-fm` |
| snd.music.midi | songs as standard MIDI | Freedoom and many free levels ship these | engine | M61e | done | rank 1; `engine/audio`, lab `music-fm` |
| snd.music.fm | the FM voice | two pairs of operators played from the archive's own instruments, as a Sound Blaster did | engine | M61e | done | rank 1; `engine/audio`, lab `music-fm` |
| snd.music.level | a song for each level | a table by episode and map; the fourth episode borrows from the first three | module | M61p | missing | rank 1 |
| snd.music.other | songs beside the levels | title, menu, intermission, story, bunny, victory, and Doom II's own | module | M61p | missing | rank 1 |
| snd.music.cheat | the music cheat | picks a level's song by its number | gen1 | M61r | missing | rank 2 |
| snd.speaker | the speaker's beeps | the `DP` lumps, for a machine with no card | none | none | not-taken | no machine we run on needs it |
| snd.card | card settings | port, interrupt and card kind, kept by the DOS setup program | none | none | not-taken | the engine's audio device has its own settings |

## Settings the original keeps (`cvar.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| cvar.mouse_sensitivity | `mouse_sensitivity 5` | 0 to 9 from the menu | classic | M61r | missing | rank 2; the series' sensitivity with the original's scale as the default |
| cvar.sfx_volume | `sfx_volume 8` | 0 to 15 | classic | M61r | missing | rank 2 |
| cvar.music_volume | `music_volume 8` | 0 to 15 | classic | M61r | missing | rank 2 |
| cvar.show_messages | `show_messages 1` | pickup and other messages shown | classic | M61r | missing | rank 2 |
| cvar.keys.move | `key_right`, `key_left`, `key_up`, `key_down` | the arrows | classic | M61r | missing | rank 2 |
| cvar.keys.strafe | `key_strafeleft`, `key_straferight` | `,` and `.` | classic | M61r | missing | rank 2 |
| cvar.keys.act | `key_fire`, `key_use`, `key_strafe`, `key_speed` | Ctrl, space, Alt, Shift | classic | M61r | missing | rank 2 |
| cvar.mouse | `use_mouse 1`, `mouseb_fire 0`, `mouseb_strafe 1`, `mouseb_forward 2` | which button does what | classic | M61r | missing | rank 2 |
| cvar.joystick | `use_joystick 0`, `joyb_fire 0`, `joyb_strafe 1`, `joyb_use 3`, `joyb_speed 2` | a joystick's buttons | classic | M61r | missing | rank 2; through the engine's gamepad bindings |
| cvar.screenblocks | `screenblocks 9` | the view's size | classic | M61r | missing | rank 2; the series' `viewsize` names it too |
| cvar.detaillevel | `detaillevel 0` | 1 is low detail | classic | M61r | missing | rank 2 |
| cvar.snd_channels | `snd_channels 3` | voices for effects | classic | M61r | missing | rank 2 |
| cvar.usegamma | `usegamma 0` | 0 to 4 | classic | M61r | missing | rank 2 |
| cvar.chatmacro | `chatmacro0` to `chatmacro9` | ten lines sent with Alt and a digit | classic | M61r | missing | rank 2 |
| cvar.mb_used | `mb_used 2` | megabytes the game takes | none | none | not-taken | the engine holds its own memory |
| cvar.device | `mousedev`, `mousetype`, `sndserver` | device names of one old system | none | none | not-taken | the platform layer does this |
| cvar.file | the settings file | a name, tabs and a value a line; words in quotes; written at quit; read from another place with `-config` | classic | M61r | missing | rank 2; our own cfg; the old file is read once if the player points at it |

## Keys into a move (`input.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| input.walk | walking and running | ahead 25 or 50, sideways 24 or 40, turning 640 or 1280, for a tic | gen1 | M61l | missing | rank 1 |
| input.turn.slow | slow start of a turn | 320 for the first 6 tics of a turn with the keys | gen1 | M61l | missing | rank 1 |
| input.mouse | the mouse | sideways turns, or strafes with the strafe button; forward walks; scaled by sensitivity + 5 over 10 | gen1 | M61l | missing | rank 1; mouse look for Quake's move and by choice |
| input.clamp | the top speed | sums over 50 are cut; strafe-running is faster than running, as in the original | gen1 | M61l | missing | rank 1 |
| input.double | double click to use | two clicks of the strafe or forward button within 20 tics press use | gen1 | M61l | missing | rank 1 |
| input.weapon | weapon keys | 1 to 8; the chainsaw shares 1, the super shotgun shares 3 | gen1 | M61m | missing | rank 1 |
| input.turbo | `-turbo` | speeds from 10 to 400 percent; a net game tells who is over 100 | gen1 | M61u | missing | rank 2; a server's rule |
| input.specials | pause and save in the move | carried as special buttons so that every player's game does it on the same tic | none | none | not-taken | our design: the server pauses and saves |
| input.freelook | looking up and down | the original has none; shots find their height by themselves | classic | M61x | missing | rank 2; off by default with Doom's own move; on with Quake's |

## The command line (`arg.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| arg.iwad | the game's folder from `DOOMWADDIR` | where the archive is looked for | classic | M61f | missing | rank 1 |
| arg.file | `-file` | archives added | classic | M61f | missing | rank 1 |
| arg.warp | `-warp`, `-episode`, `-skill` | straight into a map at a skill | classic | M61o | missing | rank 1 |
| arg.wart | `-wart` | a loose map file opened | none | none | not-taken | a level builder's help; `map` opens a loose file |
| arg.nomonsters | `-nomonsters` | no monsters | gen1 | M61o | missing | rank 1 |
| arg.respawn | `-respawn` | monsters come back | gen1 | M61o | missing | rank 1 |
| arg.fast | `-fast` | fast monsters | gen1 | M61o | missing | rank 1 |
| arg.deathmatch | `-deathmatch`, `-altdeath` | the two deathmatch rules | gen1 | M61u | missing | rank 2 |
| arg.timer | `-timer`, `-avg` | minutes a deathmatch level lasts; `-avg` is 20 | gen1 | M61u | missing | rank 2 |
| arg.turbo | `-turbo` | see `input.turbo` | gen1 | M61u | missing | rank 2 |
| arg.record | `-record`, `-maxdemo` | records a game into a file of at most so many kilobytes | classic | M61t | missing | rank 2; through our `record`, no size limit |
| arg.playdemo | `-playdemo`, `-timedemo` | plays a recording, or plays it as fast as it can and tells the count | classic | M61t | missing | rank 2 |
| arg.loadgame | `-loadgame` | starts from a saved game | classic | M61s | missing | rank 2 |
| arg.devparm | `-devparm` | the drawing speed as dots, and F1 for a picture | none | none | not-taken | the engine's own overlays and `screenshot` |
| arg.net | `-net`, `-port`, `-dup`, `-extratic` | the original's net game between machines | none | none | not-taken | our design: our own server and protocol |
| arg.statcopy | `-statcopy`, `-debugfile` | numbers handed to another program, and a net log | none | none | not-taken | the match log and the engine's logs say it |
| arg.cdrom | `-cdrom` | saves on the hard disk when run from a disc | none | none | not-taken | saves go in the player's own folder |
| arg.config | `-config`, `@file` | another settings file; arguments read from a file | classic | M61r | missing | rank 2; `+exec` |
| arg.dev | `-shdev`, `-regdev`, `-comdev` | the makers' own folders | none | none | not-taken | only of use to its makers |
| arg.video | `-grabmouse`, `-geom`, `-disp`, `-2`, `-3`, `-4`, `-nodraw`, `-noblit` | window and timing switches | none | none | not-taken | the engine's window settings |

## A frame and its clock (`frame.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| frame.tic | 35 tics a second | the whole game moves in steps of 1/35 second | gen1 | M61l | missing | rank 1 |
| frame.rate | one picture a tic | never more than 35 pictures a second | classic | M61i | missing | rank 1; quality 0 with the original's steps; smooth between steps above it, by the setting every game has |
| frame.stop | the world stops in a menu | in a single player game, with a menu open or paused | classic | M61r | missing | rank 2 |
| frame.order | the order of a tic | players think, then every thing in the order it was made, then lines and lights, then monsters and items due back | gen1 | M61l | done | rank 1; `gen1/order.hpp`; the module fills the list |
| frame.random | two random counters | one table of 256 numbers walked by two counters: the game's, and the one for looks and sounds | gen1 | M61l | done | rank 1; `gen1/numbers.hpp` (`Chance`) |
| frame.fixed | whole-number arithmetic | places and speeds in 16.16 steps, angles in 32 bits, sines from a table | engine | M61ai | missing | rank 1; the numbers it is used on are the game's |
| frame.table | the sine and angle tables | 8192 steps a turn; made by our own code, held to the original's values by a check | gen1 | M61l | done | rank 1; `gen1/numbers.cpp`; digests in `gen1_numbers_test` |
| frame.wipe | the melt | 160 strips slide down at a changing start, when the kind of screen changes | engine | M61ah | missing | rank 1; the game hands in its numbers |
| frame.wipe.fade | a colour fade | written and never used | none | none | not-taken | the original never shows it |
| frame.disk | the disk picture | a small disk while the DOS game reads | none | none | not-taken | nothing waits on a disk |

## Recordings (`demo.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| demo.header | the recording's head | version, skill, episode, map, rules and who plays: 13 bytes | gen1 | M61t | missing | rank 2 |
| demo.moves | the moves | four bytes a player a tic: ahead, sideways, turn by its high byte, buttons; one byte ends it | gen1 | M61t | missing | rank 2 |
| demo.play | the archive's recordings play to their end | three or four attract recordings, made on version 1.9 | module | M61t | missing | rank 2; the best proof that movement, monsters and chance match |
| demo.versions | older recordings | the original refuses another version with a line | gen1 | M61t | missing | rank 2; 1.9 read; others refused by name |
| demo.record | a game recorded | the turn is rounded to what the file can hold while recording | gen1 | M61t | missing | rank 2 |
| demo.end | how a recording ends | `q` stops recording; the original then quits telling the file's name | classic | M61t | missing | rank 2 |
| demo.time | `timed N gametics in M realtics` | the line after a timed recording | classic | M61t | missing | rank 2 |
| demo.ours | our own recordings of Doom | every match recorded and played as the other games' are, seeking and smooth | classic | M61v | missing | rank 2 |
