# Demo metadata, version 1.2

**Status:** in use. **Date:** 2026-12-30. **Schema:** [`demo-metadata.schema.json`](demo-metadata.schema.json).

## Abstract

A demo (a recording of a game that the game can play back) knows who played, where, when and how
it ended, but only a program that can play it can tell. This document defines one JSON format for
those facts: for one demo, or for a whole collection in one index. It is the same for every game, so
a script, a website or a demo player reads one format instead of parsing every kind of demo.

## 1. In short

One demo's facts lie in the demo itself, where its format allows it (§ 10), or in a file
beside it, named after it with `.json` added:

```
duel_foo_vs_bar_dm6.mvd
duel_foo_vs_bar_dm6.mvd.json
```

```json
{
  "format": "demo-metadata",
  "version": "1.2",
  "filename": "duel_foo_vs_bar_dm6.mvd",
  "game": "quakeworld",
  "start": "2026-12-29T19:59:40Z",
  "duration_ms": 625000,
  "maps": ["dm6"],
  "players": [
    {"id": 1, "name": "foo", "present": [{"from_ms": 0, "to_ms": 625000, "as": "player"}]},
    {"id": 2, "name": "bar", "present": [{"from_ms": 0, "to_ms": 625000, "as": "player"}]}
  ],
  "matches": [
    {
      "map": "dm6",
      "mode": "duel",
      "start_ms": 10000,
      "end_ms": 610000,
      "end": "limit",
      "players": [
        {"player": 1, "score": 24, "deaths": 17, "stats": {"weapons": {"lg": {"accuracy_pct": 38.2}}}},
        {"player": 2, "score": 17, "deaths": 25}
      ]
    }
  ]
}
```

A collection's facts lie in one file at its top, `demos.json`, whose `demos` array holds the same
objects, each with its `filename` as a path below that folder (§ 9).

Complete examples, one for each game and one index, are in [`examples/`](examples/).

## 2. Words

The key words MUST, MUST NOT, SHOULD, SHOULD NOT and MAY are to be read as in BCP 14 (RFC 2119, RFC
8174) when, and only when, they are in capitals.

- **Demo**: a file a game plays back. One file may hold several matches, or none.
- **Match**: one stretch of play on one map that has a beginning, an end and a result: a duel, a game
  of capture the flag, one level of a campaign. Warmup and the wait between maps are no match.
- **Writer**: a program that makes metadata. **Reader**: one that uses it.
- **Member**: a name and its value in a JSON object.

## 3. The form

1. A document is one JSON object (RFC 8259) in UTF-8 without a byte order mark.
2. Member names are lower case with `_` between words. A name says its unit: `_ms` milliseconds,
   `_pct` percent from 0 to 100.
3. **Times inside a demo** are whole milliseconds from the demo's first moment, as it plays at
   normal speed. A name with `_ms` that is a length (`duration_ms`, `played_ms`, `held_ms`) is a
   number of milliseconds.
4. **Dates** are as RFC 3339 writes them, `2026-12-29T19:59:40Z`. What is not known is left off from
   the right, never made up: `2004-03-19T21:05:00` (the clock of an unknown time zone),
   `2004-03-19`, `2004-03`, `2004`.
5. Whole numbers are written without a fraction or an exponent.
6. The order of members means nothing. The order of an array does, where this document says so.

## 4. What is known, and from where

Old demos cannot tell everything. A player's own QuakeWorld demo from 1998 has no date and says
nothing of the other player's accuracy. So metadata must tell a fact from a guess.

**Unknown.** A member that is missing or `null` is unknown. Both mean the same. A writer MUST NOT
write `0`, `""` or `false` for something it does not know: `"deaths": 0` says that the player did not
die.

**The source.** A value is taken to be `recorded` unless an object's `sources` says otherwise:

| Source | The value |
| --- | --- |
| `recorded` | stands in the demo: in its data, or in text the game or its server wrote into it (a closing table of statistics) |
| `calculated` | was worked out from what happens in the demo: deaths counted from the messages about them, accuracy from the shots seen |
| `inferred` | is likely but not certain: a date from the file's time or name, a mode from the number of players |
| `external` | comes from outside the demo: a tournament's results, a person's correction |

`sources` is an object from a member's name to one of those words. It speaks of the object it is in:

- `"start": "inferred"` is about that object's `start`, and about all below it if it holds more.
- A deeper member is named by its path with `.`: `"stats.weapons.lg": "calculated"`.
- `"*"` stands for every member.
- The closest word counts: that of the innermost object with one, and in it the longest path. `"*"`
  is the shortest path.

```json
{"player": 1, "score": 24, "deaths": 17, "sources": {"deaths": "calculated"}}
```

A writer that has a value from two sources SHOULD take the recorded one.

## 5. The demo object

| Member | Type | Meaning |
| --- | --- | --- |
| `format` | string | `"demo-metadata"`. REQUIRED in a file of its own; left out in an index |
| `version` | string | this document's version, `"1.2"`. REQUIRED in a file of its own; left out in an index |
| `generator` | object | the writer: `name`, `version` |
| `generated` | date | when the metadata was made |
| `filename` | string | REQUIRED. The demo's file. In a file of its own: the name alone. In an index: the path from the index's folder, with `/` between folders on every system (§ 9). Inside the demo itself: left out (§ 10) |
| `size` | integer | the file's bytes |
| `sha256` | string | SHA-256 of the file as it lies there, 64 lower-case hexadecimal digits |
| `modified` | date | the file's own time, which tells an indexer whether to read it again |
| `content_sha256` | string | for a packed file (`.gz`, `.zip`, `.qwz`): SHA-256 of the demo inside, when it was unpacked. Two packings of one demo have this in common |
| `url` | string | where the demo can be fetched |
| `game` | string | REQUIRED. Which game plays it (§ 5.1); `null` when the file could not be read far enough to tell |
| `mod` | object | the modification it was played with: `id` (its folder or short name), `name`, `version` |
| `recording` | object | how it was recorded (§ 5.2) |
| `server` | object | `name`, `raw_name` (§ 6.1), `address` (`host:port`), `program`, `settings` (an object of the server's public settings, names and values as strings) |
| `start` | date | when the demo's first moment was |
| `duration_ms` | integer | how long it plays |
| `title` | string | what to call it, for people |
| `event` | object | the competition it belongs to: `name`, `stage`, `url` |
| `tags` | array of strings | free words |
| `maps` | array of strings | the maps in it, in the order first played, each once, as the game names them (`dm6`, `q3dm17`) |
| `players` | array | everyone in it (§ 6) |
| `matches` | array | the matches in it, in order (§ 7). `[]`: it was read and has none |
| `problems` | array of strings | what kept the writer from reading all of it, a line each: `"cut short after 312 s"` |
| `sources` | object | § 4 |

### 5.1 Games

| `game` | The game | Demo files |
| --- | --- | --- |
| `quake` | Quake | `.dem` |
| `quakeworld` | QuakeWorld | `.qwd`, `.mvd`, `.qwz` |
| `quake2` | Quake II | `.dm2`, `.mvd2` |
| `quake3` | Quake III Arena, Team Arena | `.dm_66`, `.dm_67`, `.dm_68`, older `.dm_*` |
| `rtcw` | Return to Castle Wolfenstein | `.dm_57` and others |

Another game takes a name of its own: lower-case letters, digits and `_`, the game's full name and
not an abbreviation that two games may share. A file ending is no proof of the game: the writer looks
inside.

### 5.2 The recording

| Member | Type | Meaning |
| --- | --- | --- |
| `type` | string | the kind of file, by its usual ending without the dot: `qwd`, `mvd`, `dem`, `dm2`, `dm_68` |
| `protocol` | integer or string | the version of the game's network protocol, as the demo has it |
| `view` | string | `player`: what one player's client saw. `spectator`: what one spectator's client saw. `multiview`: every player, from the server |
| `seen_by` | array of integers | whose own view it has: `id`s of `players`. In a `multiview` it is left out |
| `program` | string | what recorded it, as it calls itself |
| `complete` | boolean | `false`: the file ends in the middle of its data |

A demo joined from several players' own has the `view` `player` and all of them in `seen_by`.

## 6. Players

`players` has everyone who was in the game while it was recorded, spectators too. One person who
leaves and comes back is one entry when the writer can tell.

| Member | Type | Meaning |
| --- | --- | --- |
| `id` | integer | REQUIRED. A number for this document alone, from 1. Matches refer to it |
| `name` | string | REQUIRED. The name in plain letters (§ 6.1): the last one worn |
| `raw_name` | string | the name as the game has it, when that is another |
| `names` | array of strings | other names worn in the demo, in plain letters |
| `bot` | boolean | whether it is a bot |
| `account` | string | a public account name the server confirmed |
| `country` | string | ISO 3166-1, two capital letters |
| `colors` | array of integers | the game's own colour numbers, as § 8 says |
| `present` | array | when they were there, in order of time |
| `sources` | object | § 4 |

A stretch in `present`:

| Member | Type | Meaning |
| --- | --- | --- |
| `from_ms` | integer | REQUIRED. When it began: they joined, or came to this team. `0`: they were there when the recording began |
| `to_ms` | integer | REQUIRED. When it ended. The demo's `duration_ms`: they were there when the recording ended |
| `as` | string | REQUIRED. `player` or `spectator` |
| `team` | string | the team's name in plain letters, in a team game |
| `ping_ms` | integer | the last ping the server told for them in this stretch. A spectator's stands only here; a player's MAY be left out, since a match's row has one (§ 7.2). Taken out when a demo is cut before the stretch's end |

A player who changes team or starts to watch ends one stretch and begins the next.

### 6.1 Names

Games decorate names with colour codes and with letters of their own font. `name` is what a person
would type to find the player: codes removed, a game's coloured or drawn letters turned into the
plain ones they look like, the rest as Unicode. A name with nothing left of it is written `"?"`.

`raw_name` keeps the original exactly: every byte of it becomes the character with that number
(U+0000 to U+00FF), so the bytes can be had back. It is left out when it says the same as `name`.

The same goes for a team's and a server's `name` and `raw_name`.

## 7. Matches

| Member | Type | Meaning |
| --- | --- | --- |
| `map` | string | REQUIRED. The map, as the game names it |
| `map_title` | string | the map's own title: `The Dark Zone` |
| `mode` | string | what was played (§ 7.1) |
| `mode_name` | string | what the server called it, when that says more |
| `start` | date | when it began |
| `start_ms` | integer | when play began: after the warmup and the countdown |
| `end_ms` | integer | when play ended |
| `intermission_ms` | integer | when the closing scores came up |
| `duration_ms` | integer | how long was played, pauses left out |
| `cut_start` | boolean | `true`: it was already going when the recording began, and `start_ms` is `0` |
| `cut_end` | boolean | `true`: the recording ends before it does, and `end_ms` is the recording's end. The scores are those at that moment |
| `end` | string | how it ended: `limit` (time, score or the last round), `forfeit` (a side left), `aborted` (broken off), `completed` (a campaign's level was finished), `failed` (it was not) |
| `limits` | object | `time_ms`, `score`, `rounds` |
| `overtimes` | integer | how many times it was made longer |
| `pauses` | array | each with `from_ms` and `to_ms` |
| `teams` | array | the teams, best first (§ 7.2). Left out in a game without teams |
| `players` | array | who played, best first (§ 7.2). Spectators are not here |
| `winner` | object | `{"team": "red"}` or `{"player": 1}`; `{}` for a draw |
| `round` | object | which part of a contest this is, when one is played in parts: `number` (from 1), `of` (how many there are) and `beat_ms` (the time the other side set, to be beaten in this one) (1.1) |
| `objectives` | array | the tasks of the match, in the game's order (below) (1.1) |
| `level` | object | a campaign's level: `skill`, `monsters`, `monsters_total`, `secrets`, `secrets_total`, and from 1.1 `objectives`, `objectives_total`, `treasure`, `treasure_total` (what was done or found, and how much there was) |
| `sources` | object | § 4 |

A match that a restart broke off is a match of its own with `end` `aborted`. A writer MAY leave out
one that lasted less than ten seconds.

Each part of a contest played in parts is a match of its own. In a stopwatch contest the sides change
places after the first part and the second has the first one's time to beat: `round` is
`{"number": 2, "of": 2, "beat_ms": 372000}`. `beat_ms` is left out where there is no time to beat.

An objective:

| Member | Type | Meaning |
| --- | --- | --- |
| `name` | string | REQUIRED. The task, as the game tells the players |
| `team` | string | the side whose task it is |
| `done` | boolean | whether it was done by the end of what the demo has of the match |
| `done_ms` | integer | when it was done, for the last time if more than once |

### 7.1 Modes

| `mode` | What |
| --- | --- |
| `ffa` | everyone against everyone |
| `duel` | one against one |
| `team` | team against team by kills, in any number. The number on each side is for the reader to count |
| `ctf` | capture the flag |
| `arena` | rounds with every weapon and no items, one side against another |
| `midair`, `instagib`, `race` | as players call them |
| `objective` | one side has a task, the other prevents it |
| `coop` | players together through a campaign |
| `single` | one player through a campaign |

A mode that is none of these takes a word of its own, lower case. A reader that does not know it shows
`mode_name`, or the word.

### 7.2 Teams and players in a match

A team:

| Member | Type | Meaning |
| --- | --- | --- |
| `name` | string | REQUIRED. In plain letters, and the same as in `present` and in the players below |
| `raw_name` | string | § 6.1 |
| `colors` | array of integers | § 8 |
| `score` | integer | the closing score |
| `stats` | object | the team's own (§ 8). A sum the reader can make itself SHOULD be left out |
| `sources` | object | § 4 |

A player:

| Member | Type | Meaning |
| --- | --- | --- |
| `player` | integer | REQUIRED. The `id` in the demo's `players` |
| `team` | string | the team they ended in |
| `class` | string | the class, role or character they last played as, in a game where it decides what they can do: the game's own word in lower case, `medic` (1.1) |
| `score` | integer | the closing score, as the game's scoreboard shows it |
| `deaths` | integer | as the scoreboard shows it, or counted |
| `ping_ms` | integer | as the closing scoreboard shows it |
| `handicap_pct` | number | the share of full strength they played with, when it was not 100 |
| `played_ms` | integer | how long they were in the match |
| `left` | boolean | `true`: they left before the end. The figures are those they left with |
| `stats` | object | § 8 |
| `sources` | object | § 4 |

**The scoreboard comes first.** Where the game has told the closing scores, `score` is what it told,
even if counting gives another number.

## 8. Statistics

`stats` holds what a player did in a match. All of it is optional, and a figure means the same in
every game that has it.

- Warmup and countdown are not counted. Overtime is, with the rest.
- What a player did before leaving and after coming back is one sum.
- An **enemy** is every other player where there are no teams, and one of another team where there
  are.

| Member | Counts |
| --- | --- |
| `kills` | enemies killed, whatever the game paid for them in `score` |
| `spawn_kills` | those of them who had come back to life within the last two seconds |
| `team_kills` | team mates killed. They are not in `kills` |
| `suicides` | deaths the player caused: an own rocket, the kill command |
| `world_deaths` | deaths nobody caused: lava, a fall, drowning, a trap. They are not in `suicides` |
| `spree_max` | the most enemies killed without dying |
| `quad_spree_max` | the most enemies killed during one quad damage |
| `damage_given` | damage to enemies |
| `damage_taken` | damage from enemies |
| `damage_team` | damage to team mates |
| `damage_self` | damage to oneself |
| `damage_world` | damage from what nobody caused |
| `speed_avg`, `speed_max` | speed over the ground, up and down left out, in the game's units a second |
| `ping_min_ms`, `ping_avg_ms`, `ping_max_ms` | the ping over the whole match |
| `control_ms` | in a duel: time alive after killing the other twice or more without dying |
| `captures`, `flags_taken`, `flags_returned`, `flag_defends`, `carrier_defends`, `flag_carriers_killed`, `flag_points` | in capture the flag. `flag_points`: the part of `score` that came from flags |
| `weapons` | an object from a weapon to its figures |
| `items` | an object from an item to its figures |

**Damage** is what the victim lost, health and armour together: a hit of 100 on a player with 30
health and no armour is 30. The same hit uncapped, as many games and tools count it, is 100. That is
another figure, with `raw` in its name: `damage_raw_given`, `damage_raw_taken`, `damage_raw_team`,
`damage_raw_self`. A writer MUST NOT put one in the place of the other.

A weapon's figures:

| Member | Counts |
| --- | --- |
| `shots` | shots fired. § 8.1 says what one is where that is not plain |
| `hits` | those that struck another player themselves; for a rocket or a grenade, without its blast. It makes no difference whether it hurt |
| `team_hits` | those of `hits` that struck a team mate |
| `accuracy_pct` | `hits` of `shots` in percent. A writer that knows both SHOULD write it too |
| `blast_hits` | for what explodes: times another player was struck or reached by the blast, hurt or not. One shot may reach several |
| `blast_hits_hurt` | those of `blast_hits` that cost the player health or armour |
| `blast_pct` | `blast_hits` of `shots` in percent, which may pass 100 |
| `kills`, `team_kills`, `suicides` | players killed with it |
| `deaths` | own deaths by an enemy's |
| `armed_kills` | enemies killed who had this weapon, whatever killed them |
| `damage_given`, `damage_team`, `damage_self`, and with `raw` | with this weapon |
| `picked_up` | times taken up, from the map or from another player's pack, also when the player had one |
| `picked_up_new` | those when the player had none |
| `picked_up_map`, `picked_up_map_new` | the same two, from the weapon's place on the map only |
| `dropped` | times left behind at death |
| `handed_over` | of those, taken by a team mate |
| `held_ms` | how long the player had it |

The weapons' `kills` need not add up to the player's: a telefrag or a stomp belongs to no weapon.

An item's figures:

| Member | Counts |
| --- | --- |
| `taken` | times taken. Touching one without getting anything is not taking it |
| `held_ms` | for a power: from taking it until it ran out or the player died. For armour: from taking it until another was taken or the player died, also when it was shot away before |

### 8.1 The names each game uses

**Quake and QuakeWorld.** `colors`: shirt, trousers, 0 to 15.
Weapons: `axe`, `sg`, `ssg`, `ng`, `sng`, `gl`, `rl`, `lg`. One shot is one swing, one pellet (a shotgun
fires several shots at once), one nail, one grenade or rocket, one cell of the lightning gun. A
discharge in water is no shot, but its damage and kills are the lightning gun's.
Items: `health_15`, `health_25`, `health_100`, `armor_green`, `armor_yellow`, `armor_red`, `quad`,
`pent`, `ring`, `suit`, and in capture the flag `rune_resistance`, `rune_strength`, `rune_haste`,
`rune_regeneration`.
Also in `stats`: `damage_given_armed` and `damage_team_armed`, the parts of `damage_given` and
`damage_team` that struck a player who had a rocket launcher or a lightning gun.

**Quake II.** Weapons: `blaster`, `sg`, `ssg`, `mg`, `cg`, `grenades`, `gl`, `rl`, `hb`, `rg`, `bfg`. A
shotgun's shots are pellets. Items: `armor_shard`, `armor_jacket`, `armor_combat`, `armor_body`,
`power_shield`, `power_screen`, `health_100`, `adrenaline`, `quad`, `invulnerability`, `silencer`,
`rebreather`, `suit`.

**Quake III Arena.** `colors`: the player's two colours, 1 to 7.
Weapons: `gauntlet`, `mg`, `sg`, `gl`, `rl`, `lg`, `rg`, `pg`, `bfg`. A shotgun's shot is the whole
shell. Items: `armor_shard`, `armor_yellow`, `armor_red`, `health_100`, `quad`, `battle_suit`, `haste`,
`invisibility`, `regeneration`, `flight`, `medkit`, `teleporter`.
Also in `stats`: `awards`, an object of counts: `impressive`, `excellent`, `gauntlet`, `capture`,
`defend`, `assist`.

A game or a modification with more of its own adds it as § 11 says.

## 9. The index

An index is one file for a folder and all below it. Its name SHOULD be `demos.json`, in that folder.

| Member | Type | Meaning |
| --- | --- | --- |
| `format` | string | REQUIRED. `"demo-metadata-index"` |
| `version` | string | REQUIRED. `"1.2"` |
| `generator`, `generated` | | as § 5 |
| `detail` | string | `full`, or `summary`: the `stats` were left out to keep the file small. Missing: `full` |
| `url` | string | where the folder can be fetched: a demo's address is this, `/` and its `filename`, unless it has a `url` |
| `demos` | array | REQUIRED. Demo objects (§ 5), sorted by `filename`, byte by byte |

- `filename` is the path below the index: `2004/finals/duel_dm6.mvd`. It MUST NOT begin with `/`, hold
  a `\`, a drive's letter, or a part that is empty, `.` or `..`.
- A demo inside an archive or a series of several is named with `!` between the two:
  `2004/finals.zip!/duel_dm6.mvd`. Its `size`, `sha256` and `modified` are the archive's, and its
  `content_sha256` is the demo's own.
- A folder is not an entry of its own. A reader that shows folders makes them from the paths.
- A demo that could not be read SHOULD be there still, with its `problems`, so that the next run does
  not take it for new.
- **Updating.** An indexer MAY keep an entry as it is while the file's `size` and `modified` are the
  same and its own version made the entry. It takes out the entries of files that are gone.

A demo's own file and its entry in the index say the same. When they differ, a reader takes the one
`generated` last. What a demo carries inside itself (§ 10) goes before both.

## 10. A demo that carries its own

A demo MAY hold its own metadata, so that it is one file and is listed and searched without being played.

- It holds the same JSON as the file beside a demo (§ 1), whole, with `format` and `version` as its
  first two members. It MAY be packed with zstd, as one frame that says its unpacked size.
- It leaves out what the file cannot know of itself: `filename`, `size`, `sha256`, `content_sha256`,
  `modified` and `url`. A reader fills them in from the file it read.
- It lies where one small read finds it.
- A reader believes it over a file beside the demo and over an index. A correction is therefore
  written into the demo; that changes the file's `sha256`.
- **Trimmed demos.** A program that cuts a demo moves every time to the new beginning, moves `start` with
  it, and leaves out the matches and the players that are no longer in it. A match cut at its end has
  `cut_end` and no score, winner or statistics unless they are counted again: those were the whole
  match's. A match cut at its beginning has `cut_start`; its final score still holds.
- A program that writes one into a demo MUST NOT replace one whose version it does not know.

Anyone may put the description into a demo format, their own or a game's, with the metadata block (§ 10.1):
a reader finds it without knowing the format. § 10.3 says which of the games' formats can take it.

### 10.1 The metadata block

The block stands at the end of the file, after all that the format itself puts there:

| Bytes | What |
| --- | --- |
| 8 | the letters `DEMOMETA` |
| *n* | the description: the JSON in UTF-8, or the JSON as one zstd frame |
| 8 | *n*, a whole number |
| 4 | the CRC-32 of those *n* bytes (the one of zip and gzip) |
| 2 | the block's own version, a whole number: `1` |
| 2 | how it lies in the file: `0` bare, `1` inside a record of the format's own |
| 8 | the letters `DEMOMEND` |

The numbers are little-endian. A zstd frame begins with the bytes `28 b5 2f fd`, which no JSON does: that
tells the two apart. A description of some hundred bytes is best left as it is; a long one packs to a
tenth.

**Inside a record.** Some formats are walked from record to record by what plays them, and bytes that are no
record would mislead it. There the whole block, from `DEMOMETA` to `DEMOMEND`, is the content of one record
that players pass over, and says `1`. At most 64 bytes may follow it, for a format whose own last record
must stay the last. A block too long for one record leaves out statistics until it fits, or the description
stays in the file beside the demo.

**To read it:**

1. Read the last 88 bytes of the file and look for the last `DEMOMEND` in them. Without one there is no block.
   Where it ends, the block ends.
2. When the block's version is not one you know, there is one that you cannot read. Leave it alone.
3. Go back *n* + 32 bytes from the block's end. When that is before the beginning of the file, or `DEMOMETA`
   does not stand there, there is no block.
4. Read the *n* bytes, check the CRC-32, unpack them when they are packed, and read the JSON.

Reading the last 64 KiB at once does it in one go for nearly every demo. A reader MAY refuse a description
of more than 32 MiB unpacked. When the block is bare, the demo is all that stands before `DEMOMETA`: a
reader hands that, and no more, to whatever reads the format.

**To write it:** when there is a block, take it out first, unless its version, or that of the description in
it, is one you do not know: then stop. Write the new one in its place. A program SHOULD write to a new file
and put it in the old one's place, so that nothing is lost when it is stopped halfway.

**To take it out:** when it is bare, cut the file where the block begins. Every byte of the demo is as it was
before. One inside a record goes with its record: only a program that knows the format takes it out or
writes another.

A file has one block at most. A demo that is still being recorded has none; it is written when the
recording ends, or by any program later. A demo that broke off gets the ending its format asks for first,
and the block then; when a program cannot tell where the last whole message ends, it leaves the demo alone
and writes the file beside it. A program that goes on writing to a demo takes the block out first. When a
demo is packed whole, as `.gz` is, the block belongs to the demo inside.

Writing the block changes the file's size and checksum, by which others may know the demo. A program SHOULD
NOT write one into a demo it did not make unless the person asks for it.

An example, bare, with a description as short as they come:

```text
0000  44 45 4d 4f 4d 45 54 41 7b 22 66 6f 72 6d 61 74  DEMOMETA{"format
0010  22 3a 22 64 65 6d 6f 2d 6d 65 74 61 64 61 74 61  ":"demo-metadata
0020  22 2c 22 76 65 72 73 69 6f 6e 22 3a 22 31 2e 30  ","version":"1.0
0030  22 2c 22 67 61 6d 65 22 3a 22 6d 79 67 61 6d 65  ","game":"mygame
0040  22 7d 3a 00 00 00 00 00 00 00 34 73 c8 94 01 00  "}:.......4s....
0050  00 00 44 45 4d 4f 4d 45 4e 44                    ..DEMOMEND
```

### 10.2 What a format must allow

A format can take the block when these hold:

- **What plays it stops at the demo's own end**: at an end mark, after a count, or at a length told
  before. It does not take the bytes after it for more of the demo, nor for damage. A program of one's own
  can instead look for the block first, and play what stands before it.
- **Nothing of its own must be found from the end of the file**, such as an index or a sum. A last record of
  at most 64 bytes may follow a block that is inside a record.
- **What it says of the whole file leaves the block out**: a length or a sum of the demo covers the demo alone.

The maker of a new format needs to do no more than see to these three. For a format that exists, they are
tried and not guessed: a demo with the block must play from its first second to its last, in the game that
made it and in the players people use.

A format that cannot take the block MAY keep the same bytes, the JSON or its zstd frame, in a place of its
own that its description names. Only programs that know the format find it there, so such a demo SHOULD
have the file beside it too when it is handed on. When a demo has both, the block is believed.

### 10.3 The games' formats

| Format | The block | Its place |
| --- | --- | --- |
| `.dem` | bare | after the closing message, the one that disconnects |
| `.dm2` | bare | after the end mark, a message size of -1 |
| `.dm_66`, `.dm_67`, `.dm_68` | bare | after the end mark, two numbers that are both -1 |
| `.qwd` | inside a record | after the closing message `EndOfDemo`: one more record of a message received, with the time of the record before it |
| `.mvd` | not yet | see below |
| `.qwz` and any other | not known | in the file beside it |

- **The ending must be there.** Without its closing message or its end mark a demo is not finished, and the
  game takes the block for more of it: Quake quits with an error, Quake II reports one, and QuakeWorld
  calls the demo corrupted.
- **`.qwd`** takes a block of less than 8000 bytes. It is inside a record because players measure the length
  of such a demo by walking its records.
- **`.mvd`** has records for hidden data, addressed to nobody, each block in them with a type number, and the
  place would be one of those, last before the closing message. The number has to be agreed with those
  who keep the QuakeWorld programs. Until this document names it, the description of an `.mvd` stays in
  the file beside it. It does not go after the closing message: there a player may look for the next map.

What this rests on: `.dem`, `.qwd`, `.dm2` and `.dm_66` were played to their end in the original games with a
description of about 6 KB in them, and drew as many frames as without. `.dm_67` and `.dm_68` have the same
frame round their messages. Of the players in use today, ezQuake, FTE, Q2PRO, Yamagi Quake II, ioquake3
and CNQ3 were read and not run: each stops at the demo's ending. One that shows how far a demo has come by
the file's size reaches its end a little early.

### 10.4 The date in a game's own format

The classic formats have no place for the date, and a file's own time is lost when it is copied. A
program that records one SHOULD add this line, and other programs pass over it:

```
//start 2026-12-30T22:37:33Z
```

It is the moment of the recording's first byte, UTC, ended by a newline. In Quake, QuakeWorld and
Quake II it is a stuffed line (`svc_stufftext`; a console takes it for a comment) at the end of the
first message or in one right after it. In Quake III it is plain bytes after the end of the game state's message,
inside its block, where no client reads. A recording that goes on over several levels may have one at
each level's start. A program that cuts the demo moves the first. A reader writes `start` from it
with the source `recorded`.

## 11. Versions and additions

- `version` stands before every member whose meaning may change, in a file, in an index and in a demo
  that carries its own, so that a reader knows which rules it is about to read by.
- A program that reads this format SHOULD go on reading every version released before.
- The metadata block (§ 10.1) has a version of its own: where a description lies does not change what it
  says. A block of version 1 may hold a description of any version.
- `version` is two numbers. The second grows when members or words are added: a reader of 1.0 reads
  1.4. The first grows when something changes its meaning: a reader MUST refuse one it does not know.
- 1.1 added a player's `class`, a match's `round` and `objectives`, and a level's `objectives`,
  `objectives_total`, `treasure` and `treasure_total`. Nothing of 1.0 changed.
- 1.2 added `ping_ms` to a stretch in `present`. Nothing of 1.1 changed.
- A reader MUST pass over members it does not know, and MUST NOT fail on a word it does not know
  where a table here says that others may come (`game`, `mode`, `type`, weapons, items).
- Anyone MAY add members of their own anywhere. Their names begin with `x_` and the owner's name:
  `x_mysite_rating`. This document will never define a name that begins with `x_`.

## 12. Security and privacy

- A demo comes from strangers. Names, titles and settings are text to show, never markup or
  commands. A reader MUST check a `filename` against § 9 before it opens it.
- A writer MUST NOT write a player's network address, or a password or key found in the demo (some
  games record a player's settings with them inside).
- `account` and `country` are for what the players or the server made public.

## 13. The schema

[`demo-metadata.schema.json`](demo-metadata.schema.json) (JSON Schema, draft 2020-12) checks a file of
either form. It cannot check everything: that a `player` is in `players`, that a team's name is the same
everywhere, that times are in order. What was taken out of a demo is checked once its `filename` is
filled in (§ 10). Where the schema and this text differ, this text is right.

Anyone may implement this standard, for any game, without asking.

## Appendix A. Reading a KTX statistics file

QuakeWorld servers that run KTX write a JSON file of statistics at the end of a match, and newer ones
also put it inside the `.mvd`. It is the best source there is for such a demo. Its members come over
like this, all of them `recorded`:

| There | Here |
| --- | --- |
| `date`, `duration` | the time at the final whistle, and the match's `duration_ms`; overtime is in it |
| `mode` | `mode`: `clan-arena` and `rocket-arena` are `arena`; the word itself in `mode_name` |
| `tl` | `limits.time_ms` |
| `fl` | nothing: it holds the time limit again, by mistake |
| `matchtag` | `event.name` |
| `ping` | `ping_ms`: the one value at the end, not an average |
| `stats.frags`, `deaths`, `tk`, `spawn-frags`, `suicides` | `score`, `deaths`, `team_kills`, `spawn_kills`, `suicides` |
| `stats.kills` | `kills`. For a player who left and came back it counts from the return only, as `suicides` does. When the weapons' kills add up to more, their sum is the better figure (`calculated`) |
| `dmg.given`, `taken`, `team`, `self` | `damage_given`, `damage_taken`, `damage_team`, `damage_self` |
| `dmg.enemy-weapons`, `team-weapons` | `damage_given_armed`, `damage_team_armed` |
| `dmg.taken-to-die` | nothing: it is damage taken by deaths, and 99999 without a death |
| `xferRL`, `xferLG` | `handed_over` of `rl` and `lg` |
| `spree.max`, `quad`; `control`; `speed` | `spree_max`, `quad_spree_max`; `control_ms`; `speed_max`, `speed_avg` |
| a weapon's `acc.attacks`, `hits`, `virtual`, `real` | `shots`, `hits`, `blast_hits`, `blast_hits_hurt` |
| a weapon's `kills.total`, `team`, `self` | `kills`, `team_kills`, `suicides` |
| a weapon's `kills.enemy` | `armed_kills`, not `kills` |
| a weapon's `damage.enemy`, `team` | `damage_given`, `damage_team` |
| a weapon's `pickups.total-taken`, `taken`, `spawn-total-taken`, `spawn-taken`, `dropped` | `picked_up`, `picked_up_new`, `picked_up_map`, `picked_up_map_new`, `dropped` |
| an item's `took`, `time` | `taken`, `held_ms` |
| `ctf.points`, `caps`, `defends`, `carrier-defends`, `carrier-frags`, `pickups`, `returns` | `flag_points`, `captures`, `flag_defends`, `carrier_defends`, `flag_carriers_killed`, `flags_taken`, `flags_returned` |

- Its times are seconds.
- It does not mark who left early, and gives them no colours, ping or account.
- It has no totals for teams. A team's `score` is the sum of its players', those who left included.
- The damage events an `.mvd` carries through the match are raw: their sum is `damage_raw_given`, and it
  is higher than `dmg.given`.
- The accuracy the server prints for the rocket and grenade launchers is `blast_pct`, not `accuracy_pct`.
