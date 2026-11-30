# Quake III Arena: the working notes

**A WORKING AREA**, like the rest of `porting/`: deleted when the port ends. Here we keep what
the Quake III Arena port (M65, phase 1.3) needs while it is being built: which programs we take
as references, what we take from them, the rules for taking it, and the notes behind each child
row as it lands. The design stays in `docs/` (`docs/porting-games.md`, `docs/porting/`), written
without these names.

Asked for by the maintainer on 2026-11-29: Quake III's modern community programs are its
references, as Q2PRO is Quake II's and ezQuake and MVDSV are QuakeWorld's.

## The references

| Program | What it is | Licence | What we take |
| --- | --- | --- | --- |
| The original release (1999, source released 2005) | The game, its engine and its game code | GPL-2.0 | The behaviour every compatible program keeps: the protocol, the movement, the game module's interface, the formats |
| CNQ3 | The competitive community's Quake III engine (client and server) | GPL-2.0 | Its features, not its visuals: multi-view demos, its protocol extensions, its teamplay and competitive tools, its console and config additions |
| fpsclasico | A Quake III community project the maintainer named beside CNQ3 | GPL (to be confirmed by the reader) | The same: its features, not its visuals |

Every one of them is GPL, so the clean room applies (`clean-room` skill): a reader subagent reads
them and writes facts in its own words, and the session that builds reads only those facts and
what it measures black-box by running the programs. Its first job is the inventory below.

## What we take, and how

The maintainer's rule for this port, which `docs/porting-games.md` § Extend, lift, alias states
for every game:

1. **Their features, not their visuals.** Multi-view demos, protocol extensions, teamplay,
   competitive play (rulesets, match tools, stats). A new look is not taken from them
   (`docs/porting-games.md`, the visual ports rule).
2. **Extend, don't duplicate.** A feature close to one we already have (our multi-view
   recordings and TV, QuakeWorld's and Quake II's protocol extensions, teamplay macros and place
   names, rulesets, the match server) is not ported a second time: ours is extended until it
   also covers what the Quake III program adds.
3. **Lift what we lack.** A good, useful feature none of our games has is built in the lowest
   layer every game shares and offered to every game, on by default in Quake III and off in a
   game that never had it (`docs/porting-games.md` § Improvements one game had).
4. **Their configs work.** A player's Quake III config (a CNQ3 config) runs in Shooter's Edge:
   each of its settings and commands is one of ours with the Quake III spelling a synonym,
   mapped by value where the values differ, or counted as not taken with the reason, the way
   M18k4 did for the first game's modern client (`docs/porting/settings.md`).

## The inventory the reader writes first

- Every setting and command CNQ3 and fpsclasico add or change against the original release, by
  subject (console and configs, demos, network, teamplay, competitive, HUD and menus, sound),
  with defaults and what each prints.
- Their demo formats, multi-view recording among them, and what playback offers (seeking, views).
- Their protocol extensions: what each changes on the wire and how a server and client agree.
- Their competitive and teamplay tools: rulesets and what they lock, match commands, stats,
  macros, place names.

Each row of that inventory then becomes a line of Quake III's ledger (`port-from-ledger`
skill): taken as an extension of ours, lifted for every game, mapped as a synonym, or not taken
with the reason.

## Notes by child row

(Empty until M65 is split into its child rows.)
