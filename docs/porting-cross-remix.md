# Remix between 3D games and sprite games

The classic games come in two kinds of picture. Quake, Quake II, Quake III Arena, Return to Castle
Wolfenstein and the 3D games after them draw their things as models. Doom, Wolfenstein 3D and Duke
Nukem 3D draw them as pictures that face the eye. Remix joins both, in both directions: Quake III
Arena's rocket launcher in Doom, Doom's monsters in Quake II. This page is the plan, written before
the first sprite game is started so that nothing is built once a pair of games.

The base is the one-path rule (`docs/porting-games.md` § Remix, row M145): a game at home is its
own default remix. [`docs/porting-sprite-games.md`](porting-sprite-games.md) holds the formats,
the maps and the port itself.

## The one idea: a thing is what it does, and a picture of it

- **What it does** is state and numbers: a weapon's raise, fire and put-away and their times, its
  shot, its ammunition; an item's role, size and how it lies; a monster's body, health, mind and
  blows. It never says model, bone, frame file or sprite.
- **Its picture** turns that state into something drawn. There are two kinds, `model` and
  `sprite`, and a third game's model format is still `model`.

**Both halves come from the lender.** Doom's shotgun in Quake II runs Doom's shotgun hand and shows
Doom's shotgun pictures, so no game's states are ever translated into another's. The host game
only has to do two things, each once: draw a picture of either kind, and answer the lender's
questions about its world (what does this line hit, can this box stand here, who hears this). So
a new game costs one description of itself, not one a neighbour.

| | Written once | Each game describes |
| --- | --- | --- |
| A weapon in the hand | drawing a `model` in the view; drawing a `sprite` layer in the same slot | its hand (state and time), its frames for each state, the muzzle's place |
| A thing on the floor | drawing either kind, its light and its shadow | role, size, how it lies (turns, bobs, stands still), its frames or its model |
| A shot | the flight and the hit over the host's world, the effect told by the server | speed, harm, blast, its picture in flight and where it lands |
| A monster | the think loop, the walk, sight and blows over the host's world | body box, health, mind, attacks, runs of frames, death, gibs |
| Who plays which part | the pairing, worked out from the parts | one part a thing (`rifleman`, `leaper`, `rocket launcher`) |

The last row is in for monsters (`classic/monster_parts.hpp`, a table a game in its `defs/`): a new
game writes its own table and the pairing is found from it. A part a game has nobody for falls to a
named wider part, else the map keeps its own. Weapons and items still have
tables of columns for three games; M61ab makes each game lend its own rows.

## A 3D weapon in a sprite game

This direction is the later stage of § A model drawn as sprites.

- **In the hand**: its model pictured from the eye at each of its frames, drawn as a flat layer in the
  view model's slot, lit by the sector it stands in and by its own flash. Its bob is the lender's,
  as every part of the hand is.
- **On the floor**: pictures of its model from eight sides, standing on the sector's
  floor. A sprite game's things have no height of their own; the lender's size gives it.
- **Its shots**: the host's world answers them in 3D on the converted map. Whether the host helps
  the aim up and down is a rule of the host (`cr_physics`, its aim setting), never of the weapon.
- **No clips or reloading** where the host has none, as today (`classic/lent_things.hpp`).
- **In other players' hands**: a sprite game's player is a picture with a gun drawn into it, so the
  carried weapon is not seen.

## A sprite weapon in a 3D game

- **In the hand**: a flat layer in the view model's slot, placed on the 320 x 200 screen it was drawn
  for and kept in proportion on a wide one, so it never stretches. Its frames are its state's; its
  bob is its own game's. The flash is a second picture that takes no shade.
- **Light**: the light at the eye, over the whole picture. Above quality 0 the picture's height and
  normal maps (`engine/blueprint`) let the room's lamps and the flash shape it.
- **Where its shots start**: the lender's row gives a muzzle point in the world, as a model's does,
  so trails, beams and lights begin at the gun and not at the middle of the screen.
- **In other players' hands**: a flat card in a turning hand vanishes edge on, so the figure carries
  the host's own weapon of the same part.
- **On the floor**: the picture upright, facing the eye, standing still, as in its own game.

## A sprite monster in a 3D game

- **Its body** is a box from its own radius and height, in map units, with the origin at the feet.
  It moves and is hit by that box; the picture is never what is hit. A map of the first Quake's family
  has clip hulls for two monster sizes only, so there it walks by the smallest hull that holds it
  (or the largest there is) and is still shot by its own box. One too big for the place it stands
  in is not swapped, as bosses are not.
- **Its scale** is one number a game (map units a pixel, and how tall a pixel is), so its eyes and
  feet are where its own game had them beside a player.
- **Turned pictures**: the view is chosen from the monster's heading and the line to the eye, on
  the client and once an eye: split screens, mirrors and a spectator each see the right side. A game
  says how many views it drew and which are mirrored; one with a single view always faces the eye.
- **Its walk and mind** are its own, stepped at its own game's rate and moved smoothly between
  steps above quality 0. It uses the `Body` seam the lent monsters use now
  (`classic/lent_monsters_play.hpp`), which knows nothing of pictures.
- **Light**: one light at its middle, the parts its palette calls bright left unshaded. Above
  quality 0 the normal map gives it a lit and a dark side.
- **Shadow**: a card standing at its middle and turned to the lamp, cut to the view that lamp sees,
  so the shadow has the monster's outline; the soft shade under its feet as every body has.
- **Hits by place**: a weapon that counts a head shot (Return to Castle Wolfenstein's) needs a head
  where there is no bone. The body says what share of its height is head; a model with no head
  bone uses the same rule.
- **Pain and death**: its own frames. The ragdoll needs a skeleton, so it never takes a sprite
  body; the last death frame stays, facing the eye, as in its game.
- **Torn apart**: a body whose game has a bursting death plays it when the blow passes that
  monster's own limit. One with none throws the host's gibs. Blood on walls and floor is the
  shared marks', in the monster's own colour.
- **Rising again** (a monster its game lets another raise) needs the body to be kept: a corpse is
  the same thing with its state changed, not an effect of the client.

## A 3D monster in a sprite game's map

This direction is the later stage too: the monster is drawn as sprites made from its model.

- **The world it asks** is the converted map with the sector machine's moving floors, doors and
  crushers, through the same `Body` calls. Its step height and whether it drops from a ledge are
  its own; the lines that stop only monsters stop it.
- **Waking**: the map's own ways (sound spread from sector to sector, ambush places) call the
  same "it heard something" as a noise in a 3D game.
- **Numbers**: sprite maps hold far more monsters than 3D ones, and weaker. The lender's
  monster takes the health and the damage a second of the one it replaces (`cr_monsters_match`),
  which is what evens a level out; with that off it keeps its own.
- **Death**: by its own death frames, as a sprite dies; a crusher leaves the host's pool.

## A model drawn as sprites (a later stage)

In a sprite game a 3D game's things are always drawn as that game's own kind of picture, never as
3D (the owner, 2026-12-30): the model posed at each of its frames, pictured from as many sides as
the host's figures have, at the host's pixel size and in its palette. A sprite is never turned into
3D. Until this stage is built, a sprite game borrows nothing from a 3D game. What it needs:

- **One place picks the kind.** Each thing is drawn through one call that takes its state and gives
  back a picture, `model` or `sprite`; the choice is made there and nowhere else. No rule, shot,
  hit box, sound or HUD line may ask which it was.
- **The baker is a source of sprites**, not a third kind: it fills the same sprite form a sprite
  game's files fill (views, frames, origin, scale), so the views, light, shadow and corpse rules
  above hold for it unchanged. It runs at load from the lender's model, and its pictures go in the
  local cache, never in the repository.
- **It needs from a model** what every lender already says: its frames for each state, its size and
  its origin. A held weapon is pictured from the eye, once a frame; a figure from every side.
- **What has no frames** (a ragdoll, a blend between poses) does not exist for a baked thing: it dies
  by its own death frames, as a sprite does.

## Rules, settings and quality

- **No new settings.** `cr_items`, `cr_monsters`, `cr_player`, `cr_sounds`, `cr_physics` and the rest
  take the new games' names. Whether a thing is a model or a sprite is never asked by the player
  or by a rule.
- **The HUD** follows `cr_items` as now: one feed of readings, drawn by the lender's bar, a sprite
  game's face and numbers included.
- **Quality 0** pixel for pixel is about a game at home. A mixed scene has no original to match: a
  lent thing keeps its own texels, and the host's frame (its palette and light bands under
  `vid_ref soft`) covers everything in it.

## What the three sprite games share, and what each says

**Shared, written with Doom's port.** In the engine: pictures with an origin and sides, the upright figure, its
light and shadow, the held layer, runs of frames in a game's own ticks, palette light, the low stage (M61af to
M61ah, M61c). In `kits/sectors`: rooms and walls, their 3D form, the machine that moves them (M61al, M61h,
M61k). In `classic/`: the monster's box and head share.

| | Doom and Doom II (M61) | Wolfenstein 3D (M112) | Duke Nukem 3D (M113) |
| --- | --- | --- | --- |
| Its own | archive, palette and light bands, states, monsters, weapons | its files, tile maps, push walls, its own tick, monsters, weapons | its files, sloped floors, rooms over rooms, its scripted actors, weapons and gadgets |
| Adds to the shared part | everything above | a map of tiles turned into the same rooms; bosses with one view | pictures lying on walls and floors; pictures for a player seen from outside |
| Waits on | nothing | its release's licence read first | its engine's behaviour through the clean room |

A sprite rule goes in the shared part when Doom needs it, and is widened, not copied, when the
second game differs. Return to Castle Wolfenstein lends to all three through rows its own module
fills, as it does today, so no licence tier is crossed.

## Order of work

1. **Done, inside M145**: the shared weapon, item, shot and monster descriptions say state and time and
   leave the picture to the lender's drawer. No sprite is drawn. The monster piece moves the
   pairing from columns to parts.
2. **M61a**, with Doom's port: the `sprite` kind of picture in the hand, on the floor and in flight;
   weapons and items both ways.
3. **M61b**: monsters both ways.
4. **M61c**, engine work: a sprite's shadow cut to its outline and its light by a normal map.
5. **M112a** and **M113a**: the next two games, each one description of itself.

Each row's test is a full grid: every game's weapon fired once and every monster killed once in
every host, in one lab, so a missing pair is a failed cell and not something a player finds.

## Decided (the owner, 2026-12-25)

1. **3D things in a sprite game are always sprites made from their models**, in a later stage (changed
   on 2026-12-30): § A model drawn as sprites.
2. **Sprite things in a 3D game stay flat pictures**, sharpened and lit above quality 0.
3. **A dead sprite monster keeps facing the eye**, as in its own game.
4. **Every monster keeps its own numbers**, and the balance setting evens them out when it is on.
5. **A sprite weapon in another player's hands** is seen as the host's own weapon of the same part.
