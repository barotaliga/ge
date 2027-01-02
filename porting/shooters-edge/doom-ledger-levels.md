# Doom ledger: Final Doom and level packs

References: for Final Doom, what is publicly told of its program and, for its numbers, the source the other halves name. For the level packs' standards, their published texts (Boom 2.02, MBF 2.03, MBF21 1.4, UMAPINFO 2.2, UDMF, ID24 0.99.2). No other program's source is read until it is in the GPL source list with its licence.

This half: what the owner added on 2027-01-02: Final Doom, and the lines, rooms, things and lumps that other programs brought to Doom's levels. It is a first list from the standards' names and summaries; the thread that takes a row reads that standard's text whole and adds what is missing here first.

Columns as in `doom-ledger-client.md`. All of it is rank 3.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02: 34 (34 at rank 3).

## Final Doom (`final.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| final.install | both archives found and named | `tnt` and `plutonia`, each an install of the same module beside Doom II, with its own saves and settings | module | M61ac | missing | rank 3 |
| final.names | level names, stories and titles | 32 level names and six stories each, its own title and music | module | M61ac | missing | rank 3 |
| final.skies | skies and pictures | the archive's own pictures under Doom II's names | module | M61ac | missing | rank 3 |
| final.rules | its program's differences | a body that teleports keeps its height in the first release; a charging skull bounces off the floor, as in the four-episode edition | module | M61ac | missing | rank 3 |
| final.demos | its recordings play to their end | told by version and archive which program's rules play | module | M61ac | missing | rank 3 |
| final.maps | all 64 levels converted and finished | from start to exit, secret levels too | module | M61ac | missing | rank 3 |
| final.yellow_key | the yellow key of TNT's MAP31 | the faulty release marks the level's only yellow key for several players; the mark is taken off as the level loads, by checksum | module | M61ac | missing | rank 3; the owner's one exception to the original's bugs |
| final.mapfix | the setting `sv_mapfix` | 1 mends known faults of a game's maps, 0 plays them as shipped; the server's word in a match, kept in our recordings, never used for the original's | classic | M61ac | missing | rank 3 |

## Level packs of the 1998 to 2000 standards: Boom and MBF (`boom.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| boom.level | the rule set a level pack asks for | the original, Boom, MBF or MBF21, told from its lumps or picked by the player; a recording names its own | module | M61ad | missing | rank 3 |
| boom.limits | no limits | as many rooms, walls and things as the numbers can name, the larger tree forms too | gen1 | M61ad | missing | rank 3 |
| boom.lines.general | line kinds made of bits | doors, floors, ceilings, lifts, stairs and crushers with speed, goal, wait and key read from the number | gen1 | M61ad | missing | rank 3 |
| boom.lines.more | the new fixed line kinds | every trigger for every old effect, silent and line-to-line teleports, lines that stop or push | module | M61ad | missing | rank 3 |
| boom.rooms.general | room kinds made of bits | light, damage, secret, friction and wind in one number | gen1 | M61ad | missing | rank 3 |
| boom.heights | false floors and ceilings | deep water and bridges by a second room's heights, seen from below and above, with its own colours | gen1 | M61ad | missing | rank 3 |
| boom.lights | floor and ceiling light from another room | each told by a line | sectors | M61ad | missing | rank 3; on the neutral form (M61al) |
| boom.scroll | pictures and bodies carried | walls, floors and ceilings that slide, steady or by a moving room | sectors | M61ad | missing | rank 3; on the neutral form (M61al) |
| boom.friction | ice and mud | by a line's length | gen1 | M61ad | missing | rank 3 |
| boom.push | wind, currents and pull | by a line or a thing | gen1 | M61ad | missing | rank 3 |
| boom.glass | walls seen through | with a table for the mixing | sectors | M61ad | missing | rank 3; on the neutral form (M61al) |
| boom.sky | a sky given to rooms by a line | MBF's way, turned if asked | gen1 | M61ad | missing | rank 3 |
| boom.lumps | moving pictures and switches as lumps | `ANIMATED` and `SWITCHES` replace the built-in lists | gen1 | M61ad | missing | rank 3 |
| boom.colormaps | extra light tables | between their own markers, used under water | gen1 | M61ad | missing | rank 3 |
| boom.keys | six keys told apart | cards and skulls as two sets when a line asks | module | M61ad | missing | rank 3 |
| boom.dehacked | patches of things, states, weapons and words | `DEHACKED` lumps and files in the old and the named form | module | M61ad | missing | rank 3 |
| boom.things | the pusher, the puller and the dog | and friendly monsters that fight for the player | module | M61ad | missing | rank 3 |
| boom.options | the pack's own choices | MBF's `OPTIONS` lump | module | M61ad | missing | rank 3 |
| boom.convert | these levels in real 3D | deep water as liquid, bridges as solids, glass as glass | sectors | M61ad | missing | rank 3; on the neutral form (M61al) |
| boom.slopes | extended forms of the tree | the forms newer map builders write | gen1 | M61ad | missing | rank 3 |

## Level packs of today: MBF21, UMAPINFO, UDMF and ID24 (`modern.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| modern.umapinfo | a level list of the pack's own | names, music, skies, par times, next levels, stories, endings and episodes | gen1 | M61ae | missing | rank 3 |
| modern.mbf21 | MBF21's lines, rooms, things and weapons | new flags for bodies and weapons, ready-made attacks with numbers from the patch | module | M61ae | missing | rank 3 |
| modern.dsdhacked | patches without limits | any number of things, states, sprites and sounds | module | M61ae | missing | rank 3 |
| modern.udmf | maps as text | the same rooms, lines and things with named fields | gen1 | M61ae | missing | rank 3 |
| modern.id24 | id's 2024 standard | its skies, finales, status bar, music and things, as far as its published text says | module | M61ae | missing | rank 3 |
| modern.music | songs as recordings | a pack's songs in FLAC, OGG, MP3 and WAV beside MIDI | classic | M61ae | missing | rank 3 |
| modern.big | very large levels | thousands of monsters within the frame's budget; slow ones named with their cost | gen1 | M61ae | missing | rank 3 |
| modern.named | what a pack needs told | a pack that asks for more than we read is refused by name, with what it asks for | module | M61ae | missing | rank 3 |
