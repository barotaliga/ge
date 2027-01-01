# Liquids: lava, slime and the rest

Water (`docs/water.md`, M24) is one liquid of many. A shooter's maps have pools of lava and
slime, and other games will want tar, oil, mud and stranger stuff. This page covers how the
engine generalises water into **liquid types** rather than forking it. A liquid is water's
`Stuff` with a `Liquid` added: its viscosity, its yield stress, its surface tension, what it does
to a swimmer and what it does to a body. Every system that reads a body of water reads those
numbers:

- The wind's waves are damped by the viscosity.
- The surface drifts only once the wind beats the yield.
- A swimmer strokes more slowly in a thicker liquid, floats on a denser one, and is held still
  by a strong yield.
- A body takes damage by the liquid's heat or its poison.

The look is a second, separate choice: lava drawn as a black body, slime as a turbid volume.

The roadmap is the rows `docs/goals/M30<x>.md` (one file a row; `docs/roadmap.md` lists them). The skill is
`water`.

## What the games ask of it

- **A shooter's lava and slime** (M18, Shooter's Edge). These are pools a player falls into, swims
  through, and is hurt by on a clock. The damage per tick depends on how deep he is, and the
  classic numbers are a row a game sets (M30g). The pools must read at a glance: lava glowing,
  slime green and poisonous.
- **Any game's tunable liquids.** Viscosity, density and yield are knobs. They change how the
  wind moves the surface, how a player moves in the liquid and how he is hurt. All of it follows
  from the numbers, so a game tunes a liquid by its stuff, not by a dozen separate switches.

## Homes (G8)

Everything here is generic and lives in `engine/`. The named rows are data any game can pick.
Only a game's own tuning (Shooter's Edge's ticks, M30g) lives in its plugin.

| Subject | Home | Lab | Test |
| --- | --- | --- | --- |
| A liquid's numbers, the wind on it (keep, drift), the swim it gives, its ripples | `engine/water/liquid.hpp` | `liquids` | `tests/water_liquid_test.cpp` (golden) |
| Harm: ticks on a clock, burns by thermal dose, radiant heat | `engine/water/harm.hpp` | `liquids` | `tests/water_harm_test.cpp` (golden) |
| A black body's glow: luminance and colour by temperature | `engine/water/glow.hpp` | `gpu-lava` | `tests/water_glow_test.cpp` |
| The named liquids (water, sea, two lavas, five slimes) | `engine/water/liquids.hpp` | `liquids` | `tests/water_liquids_test.cpp` |
| The body's liquid in the query, waves damped, drift, `lay_waves` for a volume | `engine/water/world.hpp` | `liquids` | `tests/water_world_test.cpp` (golden) |
| The swimmer in a liquid (both regimes) | `engine/water/swim.hpp` | `swim`, `liquids` | `tests/water_liquids_test.cpp` |
| Lava's rafts: the lake stepped, its bubbles, blows and glow level | `engine/water/lava_rafts.hpp` | `gpu-lava` | `tests/water_lava_rafts_test.cpp` (golden) |
| Lava drawn: the shared lake on the GPU, the surface, the inside | `engine/render/lava.hpp`, `lava*.wgsl` | `gpu-lava` | `tests/render_lava_test.cpp` |
| Lava's own air: smoke and embers over the lake | `engine/render/lava_air.hpp`, `lava_air*.wgsl` | `gpu-lava` | `tests/render_lava_air_test.cpp` |
| Lava heard | `engine/water/lava_sound.hpp` | `lava-audition` | `tests/water_lava_sound_test.cpp` |
| The acid: its field, what touches it, its sound | `engine/render/slime.hpp`, `engine/water/contacts.hpp`, `engine/water/acid_sound.hpp` | `gpu-slime`, `acid-audition` | `tests/render_slime_field_test.cpp`, `tests/water_contacts_test.cpp`, `tests/water_acid_sound_test.cpp` |
| Lava and slime drawn, the looks, the eye's key, the air over them (shimmer, fumes, stirs) | `engine/render/liquid.hpp`, `liquid.wgsl` | `gpu-lava`, `gpu-slime`, `se-burn` | `tests/render_liquid_test.cpp` |
| A body burned by lava or eaten by slime: its levels, what it throws, its skin, its stir | `engine/render/body_burn.hpp` | `se-burn` | `tests/render_body_burn_test.cpp` |
| The classic games' lava and slime ticks and clock as harm rows (M30g) | `genres/shooter/liquid_harm.hpp` | `se-dive` | `tests/shooter_liquid_harm_test.cpp` |

## A liquid (`engine/water/liquid.hpp`, M30a)

```cpp
struct Liquid {
  double viscosity = 0;    // Pa s (0: thin, the viscous terms dropped, water's bits kept)
  double yield = 0;        // Pa, the Bingham yield stress
  double tension = 0.072;  // N/m
  SwimScale swim;          // the kinematic regime's scales (swim_for derives them)
  Harm harm;               // what it does to a body
};
```

The `Stuff` (`world.hpp`) carries it next to the density, the temperature and the look. A
**Bingham liquid** is the simplest model with a yield: below its yield stress it does not flow
at all, and above it it flows with its viscosity. That covers lava's crust and toothpaste-like
gels, which a pure viscosity cannot.

**Viscosity 0 means "thin"**: the viscous terms are skipped, not computed with a tiny number. So
water's goldens (waves, the query, the swim) keep their bits, and a game that never names a
liquid pays nothing for this.

### The wind on a liquid

The wind feeds a wave of wavenumber k and angular frequency ω at a growth rate (Plant 1982):

    β = 0.04 (u*/c)² ω · (ρ_water / ρ)    u* = √Cd · U,  Cd = 1.3e-3,  c = ω/k

The liquid's viscosity drains the wave's energy at `4 ν k²` (Lamb), with ν = μ/ρ. A wave keeps
the share `1 − loss/β` of what the wind would give it, clamped to 0..1 (`wind_keep`). Short waves
die first. Water keeps everything a picture shows. A runny mucus (0.05 Pa s) keeps its ripples
past half a metre. The toxic slime (2 Pa s) keeps only swells longer than its pit. Lava keeps
nothing. `damp_waves` applies the share to a body's laid components when it is made; `ripples`
lays a short band of capillary-gravity waves (ω² = gk + (σ/ρ)k³) for the render.

Experiments on wind over viscous liquids (Paquier, Moisy and Rabaud 2015, 2016) show the wind
speed needed to raise waves rising with the viscosity. Below that speed the surface only shows
slow, wrinkled undulations. This growth-against-loss model keeps that trend in a closed form a
game can afford.

**Drift.** The wind's stress is τ = ρ_air Cd U². Water drifts at 3 % of the 10 m wind. A viscous
liquid drifts as a sheared layer of depth h, at `(τ − τy) h / μ` capped at that 3 %, and not at
all while τ ≤ τy (`drift`). A 10 m/s breeze is 0.16 Pa: the toxic slime's 0.2 Pa yield holds it
still, while a 22 m/s gale moves it slowly. Lava and the gel never move.

### Swimming in a liquid

Both regimes of `swim.hpp` read the liquid at the swimmer's waist:

- **The kinematic regime** (a first-person game's) scales its wish speed, friction and idle sink
  by the liquid's `SwimScale`. `swim_for` derives the scales from a default swimmer's stroke:
  90 N of thrust against a quadratic drag (A = 0.12 m², Cd = 1) plus the Stokes drag 6πμr, and
  the yield's grip (τy over 1.8 m² of skin) taken off the thrust.
  - The speed share is that stroke's speed in the liquid over its speed in water.
  - Friction scales by its inverse.
  - The sink scales by the body's buoyancy, (1013 − ρ)/13, clamped to ±1. A negative sink means
    he rises: a swimmer floats high on lava and on the denser slimes.
- **The body regime** adds an implicit Stokes drag on the body's velocity, plus the yield's grip:
  a velocity the yield's force can stop within the step is stopped. A body in tar stays where it
  fell.

A game can overwrite `swim` after `liquid()` gives it the row, when its own feel matters more
than the numbers.

### Harm (`engine/water/harm.hpp`)

- **Ticks** (`HarmKind::chemical`): `tick[level − 1]` health every `interval` s, at immersion
  levels 1 (feet), 2 (waist) and 3 (all in). The clock keeps running out of the liquid, so leaving
  and re-entering does not reset it, unless the row sets `restart`: then the clock starts again on
  going in, the step after going in deals a second tick at once, and a dip in and out deals early
  (the classic games' rule, `genres/shooter/liquid_harm.hpp`, M30g). A game sets its own numbers.

- **Burns** (`HarmKind::heat`): the skin is wetted on a share of the body by level (0.15, 0.5,
  1). The heat flux into it is `h (T − 35 °C)`, plus any `outside` flux. Damage follows the
  **thermal dose** D = Σ q^(4/3) dt, with q in kW/m² (Eisenberg's probit for thermal radiation).
  The doses that mark the grades are:

  | Grade | Dose |
  | --- | --- |
  | Pain | 92 |
  | First-degree burn | 105 |
  | Second-degree burn | 290 |
  | Third-degree burn | 1000 |
  | Lethal (half of those exposed) | 2376 |

  The lethal dose is one life (100 health), so `per_dose` = 100/2376. Lava kills a body all in
  within a second, and a body feet first in a few seconds.
- **Radiant heat** (`radiant_flux`): a hot disc of radius R at temperature T heats a face h above
  its middle by εσT⁴ · R²/(R² + h²). Over open melt at 1150 °C that is about 200 kW/m², pain in a
  tenth of a second. Over a 700 °C crust it is under a quarter of that. A game decides whether to
  pass it in as `outside`, since it is lethal at a distance a game may not want.

## The named liquids (`engine/water/liquids.hpp`)

| Row | ρ kg/m³ | μ Pa s | τy Pa | °C | Harm | What it is |
| --- | --- | --- | --- | --- | --- | --- |
| `water` | 1000 | 0.00114 | 0 | 15 | none | fresh water |
| `sea` | 1025 | 0.00122 | 0 | 15 | none | sea water |
| `lava` | 2600 | 400 | 100 | 1150 | heat | molten basalt, a pāhoehoe flow's melt |
| `lava-crusted` | 2450 | 20000 | 2000 | 1100 | heat | basalt near its solidus under a thick crust |
| `slime` | 1150 | 2 | 0.2 | 25 | 4, 8, 12 a s | the toxic green slime |
| `slime-gel` | 1030 | 30 | 20 | 15 | 2, 4, 6 a s | a clear jelly |
| `slime-mucus` | 1010 | 0.05 | 0.01 | 20 | none | a pale runny mucus, like egg white |
| `slime-sludge` | 1250 | 5 | 3 | 20 | 3, 6, 9 a s | an olive sludge under scum |
| `slime-tar` | 1100 | 3000 | 50 | 30 | none | a black tar |

Basaltic lava's viscosity runs from 10² to 10⁴ Pa s depending on its temperature and crystals,
with yield stresses from tens to thousands of Pa. Its bulk density is 2.4–2.8 t/m³. The two rows
sit inside those bands. The slimes' numbers are ordinary non-Newtonian fluids (gels, mucus,
sludges, bitumen) at room temperature. `liquid(name)` returns a row's `Stuff`; an unknown name
logs a warning naming the rows and gives water.

## Drawn (`engine/render/liquid.hpp`, M30b–M30c)

A liquid body is a grid of 96 × 96 quads over its box at its level, drawn after the opaque scene
over a copy of the scene's colour and depth. The pass reads the copy, so the pool is seen through
and feathered at its shore. It does not touch the water's passes. The look is a `LiquidLook`
picked by name (`find_liquid_look`): `lava` and `lava-crusted`, and the five slimes.

### Lava: the living crust (M131)

Lava is not a picture of plates. It is a lake of **rafts**, solid pieces of crust that ride on melt
which turns under them, and everything that happens to it happens to the rafts.

**The lake** (`engine/water/lava_rafts.hpp`, deterministic, 30 steps a second, about 0.4 ms a step
for 420 rafts). The melt is a slow flow without end: a few turning eddies and a few places where it
wells up and sinks, moving over minutes. The rafts are bodies on it. They drift, spin and shoulder
each other apart; where the melt spreads they part and a seam opens, where it gathers they jam and
squeeze. A raft is born on open melt as a thin red skin, grows into the room it has, blackens as it
ages, and in the end tips on one edge and goes under. Gas comes up: a bubble swells under its skin
for a second or two, its skin thins to a glowing net, and it bursts, throwing drops; a rare great one
goes off as a blast that breaks the rafts over it.

**One lake for every pool.** The lake is a tile 51.2 m a side that repeats without a seam. Each body
lies on it at an offset of its own by its level (`lava_offset`), carried by its flow, so pools that
touch at one level join, and a map's cost is one lake's however many pools it has. Looks that ask for
another plate width or cover have a lake of their own (`lava_lake`).

**What the melt remembers** (`lava_field.wgsl`). The heat map is stepped with the lake: x is the
melt's heat. It is kept hot under a raft, laid bare as the raft moves off, and cools from then on as
a hot face does, faster the hotter it is. So the seam behind a drifting raft is bright and the one it
closes on is dull, without anything saying so. y and z are the surface's height and its rate, a thick
liquid's: a blow's ring runs out a metre or two and is gone.

**A pixel** (`lava.wgsl`) asks the raft map for the four rafts nearest it, and finds whose hull it is
in: a round piece with an outline of its own, cut straight where it met a neighbour, its edge torn by
its own relief. On a raft it is rock, a glassy black skin with ropy folds that turns with the raft,
its cracks open while it is young, squeezed or struck. Between rafts the ray goes on down under their
tops (`kRaftStands`, 7 cm), so a seam has depth: it meets a raft's glowing side or the melt. The
relief is two textures made once on the GPU (`lava_skin.wgsl`); a pixel works out no noise.

**The glow** is a black body's. The temperature is read through a 32-entry table (600 to 1700 K)
worked out on the CPU by `water/glow.hpp`: Planck's law weighed by the CIE colour-matching functions
(Wyman, Sloan and Shirley's multi-lobe fit), giving cd/m² and linear sRGB. 1150 °C is about
2900 cd/m² of deep orange at ε = 0.9. That is many times the white the eye is adapted to indoors, and
a red so far past white bleaches to pink in the tone curve, so `lava_glow` gives it film's shoulder:
the red is held near white, and only the hottest melt spills into yellow. A dimmer melt is a redder
one, never a paler one. An eye keyed to daylight would see the melt go out, so its hottest never falls
under 1.2 times the frame's white (`film_gain`). The sky and the sun reach a lake through its own
smoke (`kLakeSmoke`): a pale sky mirrored whole turns orange melt pink and black rock blue.

**Its air** is the next section's. A fog a map lays over all of a place (`render/fog.hpp`) would grey
the black of the lake's rock, so the lake keeps part of its own contrast through it (`lava_haze`).

**Bubbles and drops** are solid shapes over the surface (`vs_blob`), lit by the same rules. Drops are
fine: 1 to 4 cm in radius from a blast, half that from a bubble, half of them finer still and leaving no
splat (`throw_drops`). What stands over the melt stops them: a drop is gone for good from the moment its
flight meets a cell of the cover with less room than it needs (`lava_drop_flies`), and a bubble too high
for the room over it is not drawn.

**Its light moves** (`lava_lamp_level`). How brightly the lake glows round a point against its mean:
the level of a lamp that stands for that much of a pool, so the walls dim as it crusts over and flare
as it bursts. Its mean over time is 1.

**What enters it** (`touch_lava_body`, called by `wade_liquids`, `plunge_liquid` and
`break_liquid_crust`). A leg shoves the rafts it meets, drags them along and breaks the ones it walks
through the middle of; the melt it has passed through lies open behind it. A blow breaks the rafts it
lands on, throws the pieces and a crown of drops out from the point, and leaves a white-hot hole that
skins over.

**Its sound** (`engine/water/lava_sound.hpp`) is the same lake heard: a rumble and a slow glugging as
loud as the pool is near, wide and open there now, a hiss, the skin's ticks, and each burst, blast,
cracked plate and plunge where it happened. `lava_places` gives the pools to `lava_bed_update`.

**In the classic games.** Every lava pool of a map is a body on the lake, those a map raises and
drains too: each frame `move_liquids` (`kits/bsp/app/bsp_liquids`) writes a moving pool's level, box
and floor where its brush model stands, and its lamps and haze go with it. `level_lava_lamps` gives each
of a pool's lights the level of the lake under it, so the walls flicker with what is seen
(`BspDraw::lava_levels`, a frame behind). What goes in is what the acid is told
(`shooters_edge/client/world/acid_things`): a body, a gib, an item, a shot or a blast breaks the crust as hard
as it hits, what lies in it parts the plates, and a player's leap is a blow by how fast they fell. The
sound is `client/lava_ear`: a bed for each lake, less behind a wall, gone 32 m off and in a paused game.

**Exposure.** Lava is thousands of cd/m² in a night of 0.001. The frame has to adapt to the
scene's emitters, not only to the sky. `FrameView::adapt_cd` is the luminance the eye adapts to
from the scene's own lights. It is passed to the frame's white point and to the night's
pre-exposure (keeping fp16 from overflowing), and `adapt_for(look, key)` returns it for a look.
The neutral tone curve whitens a saturated red's shoulder, so a view of lava keys it at 1.5×
the melt. That is how a photograph exposed for the lava holds it orange.

### Slime

Each slime is a turbid volume:

- **Its own colour** is the Kubelka–Munk reflectance of a thick layer, R = 1 + K/S − √((K/S)² +
  2K/S), from its absorption K and scattering S per band.
- **What lies behind it** is seen through exp(−(K + S)d), where d is the distance through the
  liquid read off the scene's depth. So the gel shows the stones on its bed, greener the deeper
  they lie, while the toxic slime is opaque.
- **It is a surface that moves**, stepped on the GPU round the eye (§ The acid): the marbling, the
  bubbles, the froth and the stains below all ride it.
- **Marbling**: bright threads through a dark deep, at three sizes, hanging at three depths under
  the surface along the refracted ray, so the threads slide over one another as the eye moves.
- **Bubbles**: fat domes swell, thin, take an oil's colours and burst (each a true sphere the ray is
  met with, up to 16 near the eye), and small ones crowd where it froths, in three sizes.
- **Scum** lies in clotted patches that ride the marbling and part where something went in.
- **An oily film** lies in patches. Its thin-film interference (n = 1.45, a few hundred nm)
  tints the reflection.
- **Glow**: the slime's own light hangs in its threads and breathes. It answers the room
  (`slime_glows`, `slime_read.wgsl`): whole where a level face is lit half as a white one or more,
  15 % of that in the dark, in the threads, where it eats, along the rim and in the gas alike.

| Look | Reads as |
| --- | --- |
| `slime` | an acid green: bright threads turning in a dark deep, fat bubbles, a low vapour, a faint glow (60 cd/m²) |
| `slime-gel` | clear green-cyan glass; the bed shows through |
| `slime-mucus` | pale milky yellow-green, glossy, small bubbles |
| `slime-sludge` | olive-brown under grey-brown scum, an oily sheen between, bubbling |
| `slime-tar` | black glass with an oil's sheen in patches, a rare slow bubble |

### The acid (M130)

The slime is an acid: it flows, and it reacts to what enters it. `SlimeLook::acid` says how much (the
toxic slime 1, the sludge 0.6, the gel 0.4, the mucus 0.3, the tar 0.12).

- **The field** (`engine/render/slime.hpp`, `slime_field.wgsl`). A torus of 384 × 384 cells of 5 cm
  laid on the world round the eye, one a level of slime, three levels at most. A cell holds
  the surface's height and its velocity, and what the stuff is doing there: the reaction, the froth,
  the pigment (the marbling) and the stain. A step (60 a second, half as
  many for a pool over 8 m away or a late frame, at most 3 a frame) carries it all
  along its own flow, stirred by nine turning waves that push nothing together, held back by the
  liquid's own thickness, so the threads draw out, fold and never blur to one green. Moving the eye
  moves the window and nothing in it. A clock that jumps lays it anew, already turned.
  A level nothing on the screen shows takes no step: it stands still, and goes on from there when it is
  seen again, what a body did in it faded meanwhile.
- **What touches it** (`engine/water/contacts.hpp`). A game notes what is in its liquids each frame
  with an id, a size, a speed and a matter. The list says what just went in, how long each has been
  in and what left. `acid_bite` is how each matter takes it: flesh fizzes, bleeds and is eaten, metal
  corrodes, stone hardly minds, energy boils what it hits. The bite is worst at the first touch and
  falls to a third while the thing stays in.
- **What it does then.** A pit is punched in the surface and a crest runs out; the rim boils and
  pushes the stuff away in jerks; froth rises and runs out along the bright threads, so it has
  fingers and never a circle; the flesh's blood spreads as a stain that browns, fizzes and is gone.
- **What leaves it.** Vapour stands over what reacts and curls with the marbling
  (`slime_air.wgsl`). `slime_spatter` throws drops off each dome that bursts and off what is being
  eaten. `liquid_splash` throws a crown of it where something falls in.
- **What it does to a body** (§ A body burned or eaten): a seething film over the skin, raw pits with
  a bright eating edge, and drips running off it on the way out.
- **What it sounds like** (`engine/water/acid_sound.hpp`). A bed of four layers off the same list: the
  pool's simmer, the hiss and fizz of what it eats, the boil under a fierce one. A bite as a thing goes
  in, spits and small bubbles over it, a wet burst for each dome. `acid-audition` meters it.
- **What the classic games tell it** (`games/shooters_edge/client/world/acid_things.hpp`, one path live, in
  a recording and on TV; the modern look only). Every figure drawn by a slime within 15 m of the eye
  is measured where it stands (`figure_box.hpp`; a long lying body in runs along its length): walking
  and limp bodies, thrown gibs, items, crates, shots in flight, each by its model's matter. Shots and
  blasts are lines and points against the surface: the shared effects' (`acid_strikes.hpp`), and
  Quake III's off its own scene (`games/q3/client/q3_strikes.hpp`). A thing through the surface opens a
  crater and throws a crown, once; a shot keeps its key while it is drawn. The drops take the map's
  light where they fly. One bed plays for the whole world off the nearest slime (`acid_ear.hpp`),
  with a burst for each dome. Damage and rules are not touched.
- **From under it** (`slime_under.wgsl`): a burning murk with clouds sliding past, shafts where the
  marbling overhead is thin, strings of bubbles, the lid rolling and bright, and a pale sting
  creeping in from the edges.
- **The room's light by the spot** (`set_liquid_light`): under the living light a pool's grid stands in
  for the one grey `room` (`room_at`): scum and haze are warm by a flame and dark in a shadow.
  Lava's cooled rock takes it too; its glow is its own.
- **What it costs.** The light (the sun through the clouds, the sky, the room) is worked out once a
  vertex. A stretch of gas is an exact integral, so five suffice over calm slime (nine where some of
  it reacts, `Slime` keeps the most any of it can), and its wisps and the murk's clouds are reads of
  the pigment, a noise already made. The mirror is marched only where the surface mirrors.
  Numbers: [perf.md](perf.md).

## In the light (M30e)

- **The scene in the surface.** Every body mirrors the scene, not only the sky. The reflected ray
  is marched through the scene's depth copy that the pass already makes: 24 steps that grow with
  distance out to 80 m, then five halvings onto the hit. The colour copy is read where the ray
  meets the scene, faded toward the screen's edges and the end of the march, and the sky's light
  is used where it meets nothing. The Hi-Z pyramid is not used, because it keeps each texel's
  farthest depth (the bound a cull needs), while a ray needs the nearest to skip empty space.
  `Liquids::reflections` turns it off.
- **The heat shimmer.** The air over lava bends a ray through its rising cells
  (`LavaLook::shimmer`, 2 mrad a metre of hot air by default). The bend is summed along the ray
  through a layer 3 m deep, strongest at the surface, falling off over half a metre (`kHeatScale`). Lava's own surface
  is looked up where its bent ray lands. What is seen across the lake is drawn again through the
  bent rays by a box over the body, drawn after the surfaces.
- **The crust broken.** `break_liquid_crust(liquids, body, x, z, radius, t)` is a blow to the lake's
  rafts (§ Lava: the living crust). A game calls it when its simulation sees something land in lava.

## From below (M30h)

An eye under a body's level, inside its box (`Liquids::eye_under`, found by `prepare_liquid`),
sees the liquid all round it. One full-screen triangle is drawn after the surfaces, in the same
`liquid` pass, so the pass table keeps its rows.

- **Slime is a fog of its own colour.** The scene fades into the Kubelka–Munk colour of a thick
  layer over exp(-(K + S) d) of the path. That colour is lit by the light reaching the eye's
  depth: the sun, the sky and the room over the surface, dimmed on the way down by the two-flux
  diffuse attenuation sqrt(K (K + 2 S)). The slime's own glow is added. The view wobbles slowly.
- **Its surface from below has no window.** Only water has Snell's window up out of it. A ray
  that meets the slime's surface before the scene sees the slime itself, its veil, as the thick
  stuff hides what is over it. A scum's patches show on it as dark undersides.
- **Lava is opaque.** The melt's own glow fills the view, two veils of it heaving slowly upward past
  the eye at their own depths, so it stands in something. The eye is keyed to the melt at 0.6 of a
  white face's luminance, so the view stays orange and the tone curve does not whiten it. Only what
  touches the eye shows through the first few centimetres.
- **With a game's reach, lava is a goo the eye sees into.** A game that lets its players fall in lava
  and swim out (Shooter's Edge) sets `under_reach`, and the eye sees a thick red-hot goo instead. The
  scene fades into it over exp(-b d / reach) with b = (0.6, 1.1, 1.6) by band, so red carries
  farthest, and where it is dimmer it is redder, as with anything that glows. Overhead is the crust
  from below: the rafts pass as dark slabs, red where they are thin, with bright melt between them.
  Nothing of the room shows through it.
- **A game's least view (`Liquids::under_reach`, m).** A toxic slime's attenuation is hundreds
  per metre, so an eye in it honestly sees two centimetres. A game that wants to see where it
  swims sets a reach: no band's attenuation passes 3 / reach, so the reach is where 5 % of the
  scene is left. The colour is kept, because the veil's colour is the stuff's own. 0 (the
  default) leaves the liquid as thick as it is.

Not yet: the waterline split for an eye at the level (the water's lens plate,
`render/underwater.hpp`).

## The air over it and bodies in it (M30j)

The air over a body is drawn after the surfaces, in their pass (`liquid`): one box
`kShimmerHeight` (3 m) deep over the body's plan for the haze, the gas and the plumes together,
only its far faces, so each pixel is shaded once whether the eye is outside the box or in it. The haze over lava
is not marched; over slime the same exact weight is taken over five to nine stretches, since its gas
stands where it reacts (§ The acid). A layer whose density falls off
as exp(-h / s) with the height h over the level has an exact weight along a straight ray,
s |e^(-h0/s) - e^(-h1/s)| / |dir_y| between the ray's entry and its end (the scene, or the
surface), so a pixel pays two exponentials for the whole layer and reads its noise once. A pixel
whose bend would be under a third of a pixel reads no noise and no scene, and gas under a 512th of
cover is not lit.

- **Lava's heat haze** (`LavaLook::shimmer`, rad a metre at the melt). The hot cells rising over
  the melt bend a ray by the hot air's weight along it times the cells' push (two octaves of a
  two-channel value noise, both components from each lattice hash, rising with the air at about a metre a second) read once at the ray's lowest stretch.
  2 mrad a metre at the melt, the hot air e-folding over half a metre (`kHeatScale`): across a
  lake from 1.6 m over it the walls beyond waver by a pixel or two, only just over the melt. What lies across the lake is drawn again through the bent ray,
  and the lava's own surface is looked up where its bent ray lands. That scene is a copy with no
  liquid in it, so a ray that lands on any pool is left as it was drawn: each lava knows the 16
  nearest other bodies on the screen (`kLiquidOthers`). The gas is laid over the bent
  scene in the same fragment (opaque there), or alone over the melt (premultiplied).
  The hot air stops at what stands over the melt (`engine/render/lava_heat.hpp`). The tops that hold the
  smoke down (`set_air_tops`, below) are laid into a small texture a pool: the ceiling over each cell, and
  the share of the heat that stands over a ceiling. That share is all of it in the open and none over
  a floor, bridge or lift, but for the last half metre (`kHeatSpill`) to an open edge, where the
  column rising past the edge leans in, easing to nothing. A pool with such cover takes its ray in steps of
  half a metre, 24 at most; one that lies open all over keeps the exact weight.
- **The gas over it** (`FumeLook`). Lava's is marched on its own (below); the toxic slime has an
  acid vapour (0.12 per metre, 0.3 m) a pale yellow-green lit by the room and its own glow; the
  sludge a damp haze. A slow noise drifting over the surface thins and thickens it into wisps.
  Its optical depth is its weight times its density; it is laid over the picture premultiplied.
- **Stirred round a body in it** (`LiquidStir`, `set_liquid_stirs`). A body burning in lava throws
  up a plume of hotter air and smoke, one wet with acid in slime a plume of fumes. A plume is a
  column over the stir whose density falls off as a Gaussian of the distance to its axis and
  exp(-h / 1.2 m) up it. Its weight along a ray is taken at the ray's closest approach to the axis
  (the Gaussian's integral across it, sqrt(pi) r over the ray's share across the plan), clipped to
  the ray's stretch in the box. At most `kLiquidStirs` (8) a body, the strongest kept.

### The air over a lava (`engine/render/lava_air.hpp`, M137)

Everything in the air over a lake comes off the lake. A glowing volume laid over a pool, however soft,
reads as a slab of orange with a flat top: the same over black rock as over open melt, and bright all
the way up. Here the smoke rises where the melt is open now, and it is lit by that melt from below.

1. **What the melt sends up** (`lava_air_map.wgsl`, a compute dispatch a pool). A map over the pool,
   cells of 0.25 m and up (160 a side at most): how brightly each cell shines (a black body's red
   against the hottest melt's), how much smoke it gives, how open it lies and how high its air stands.
   It is read off the lake's rafts and heat map as they stand in this frame. Four mips under it.
2. **The march** (`fs_air` in `lava_air.wgsl`, the `lava.air` pass). A ray a block of 2 to 4 pixels a
   side by the picture's height, at most 18 steps, through 5 m of air (`kAirTop`).
   - *Columns*: a broad noise stands bodies of smoke with clear air between them. What is at a height
     came from a foot off to one side, by a slow draught that is stronger higher up.
   - *Billows*: two reads of the cellular channel of the cloud's noise, climbing and rolling, carve
     round heads and folds into them.
   - *Clear while hot*: the gas turns to smoke over its first metre and a half, so the lake under it stays
     crisp and the columns stand in the air over it.
   - *Light from below*: a point reads the light map at the mip as wide as it is high, which is the melt
     as seen from there. So a seam lights a curtain over itself, a raft leaves a dark one, and high up
     all of the lake is one glow. The smoke under a point shades it: a billow is bright beneath and
     dark on top. The nearer light is a yellower one, the farther a redder.
   - The smoke parts round the eye, so standing in it is a veil and not a wall.
3. **Laid on the picture** (`lava_air_up.wgsl`). The four rays of a square of blocks start a quarter of
   a step apart, and a pixel takes all four alike: 18 steps read as 72. A ray that stopped at another
   surface than the pixel's counts for little, so a post keeps its edge. The place's own fog lies over
   the smoke at the smoke's distance (`local_fog_over`).
4. **Embers** (`vs_ember`). 320 flecks in a square of 22 m round the eye, each a pure function of its
   number and the clock: it leaves the melt where the melt is hot, wavers up on the draught, cools and
   goes out. Drawn as streaks of their own motion, never thinner than a pixel, behind what stands before
   them.

**Under a floor.** `set_air_tops` gives how high the air stands over each cell of a pool (a byte,
0.05 m a unit; 255 open): no smoke rises through a bridge or a lift standing over the melt. A body with
only a `LiquidCover` gets it from that, open or not. `Liquids::fumes` switches the air off.

### A body burned or eaten (`engine/render/body_burn.hpp`)

What a figure in lava or slime shows is a game's presentation, stepped a frame at a time from how
deep it stands in which liquid (1/3 its feet, 2/3 its waist, 1 all in):

| Level | In | Out |
| --- | --- | --- |
| heat | up with a time constant of 0.35 s, to its depth | down over 0.9 s, then at least 0.1 a second |
| charred | up toward 1 at 0.5 s over the heat | worn off evenly, a whole char in 4 s |
| acid | up over 0.4 s, to its depth | down over 1 s |
| etched | up toward the acid over 0.9 s | worn off evenly, a whole etch in 3.5 s |

Waist deep in lava for two seconds and out, the flames are out within about a second, the smoke
thins over two, and the char is gone about three seconds after it is out.

- **What it throws** (`body_burn_births`, particles for the pool): smoke off the skin, black and
  thick while it burns and greyer as it cools (34 puffs a second at full heat); small flames off
  six spots on the body fixed by its seed, the weakest going out first as it cools (licks of
  1500 K that cool as they rise, 70 a second at full heat); a few embers; pale yellow-green fumes
  off acid-wet skin. Nothing is born under the liquid's level.
- **What its skin shows** (`MorphBurn` on a morph draw): soot in patches of value noise fixed to
  the model's frame that spread over it as the char grows, a brown scorch at their edge, embers
  glowing deep orange in the char's cracks while it is hot, and the acid's bleach and pits.
- **The crust broken** where it fell in (`break_liquid_crust`).

Shooter's Edge keeps one a body by entity (`client/effects/burning.hpp`), under the switches `r_burning`
(the body), `r_heathaze` (the shimmer) and `r_fumes` (the gas, base and stirred). The `se-burn`
lab shows all of it on the shareware maps' lava and slime with the passes' cost.

## Wading (M30k)

A body moving through a lava or a slime leaves its mark on the surface, and how the surface moves
says how thick the liquid is (`engine/render/liquid_wade.hpp`). A game hands the bodies standing
in its liquids each frame (`LiquidWader`: the feet, the height); `wade_liquids` stamps each
body's track onto the body of liquid it stands in, a stamp each 0.45 m moved and a small one
every 0.7 s standing still, the latest 48 a body. The surface draws from every stamp:

- **The furrow.** A trough along the track as wide as the body, its lips raised either side (the
  shape (1 − ρ²) e^−ρ² across it, which moves no liquid), filling back in slowly: the liquid
  parts round the legs and closes behind them. A **bow** piles up ahead of a body moving on.
- **The rings.** A packet of waves runs out from every stamp, dying as it goes and spreading as
  1/√r; summed along the track they are the wake. Rings shorter than a few pixels are left out.
- **Lava's crust torn.** The rafts are shoved off the legs, dragged along and broken, and the melt
  they covered lies open behind the body until new crust forms (§ Lava: the living crust).
- **Slime's scum parted.** What floats (scum, grime, debris) is pushed off the furrow, and a
  glowing slime glows brighter where it was stirred.

The look's **viscosity** (`WadeLook::viscosity`) is the surface's thickness relative to water's.
It is the picture's knob, not the stuff's viscosity (lava's is hundreds of thousands of times
water's; a surface that thick would not move within a game's seconds). Water is 1, the slimes 2
(a gel 3, a sludge 2.5, tar 8), lava 4 (crusted lava 5). Every rule is a power of it:

| | Water (1) | Slime (2) | Lava (4) | Rule |
| --- | --- | --- | --- | --- |
| The rings' speed | 0.70 m/s | 0.49 m/s | 0.35 m/s | v^−½ |
| Their wavelength | 0.30 m | 0.42 m | 0.60 m | v^½ |
| Their life | 1.6 s | 1.35 s | 1.1 s | v^−¼ |
| The furrow closing | 0.45 s | 0.9 s | 1.8 s | v |
| The crust healing | | | 6 s | v |
| The furrow's depth | 10 cm | 12 cm | 14 cm | v^¼ |

So a thicker liquid's rings are longer, slower and reach less far (1.1 m on water, 0.4 m on
lava), and its furrow is deeper and stays open longer. The surface's vertices take the furrow and
the bow (the rings are shorter than the grid); the pixels take all of it, its slope from the
height's change across the pixel's quad. The same surface is worked out on the CPU
(`wade_height`) for the lab's charts and the test. Shooter's Edge stamps every player whose feet
are in lava or slime (`r_wade`).

**A plunge** is a thing crossing the surface: a ball of lava hurled out of a fire spout and
falling back, a grenade into slime (`plunge_liquid`). It is one stamp with no track. Going **out**
it heaves the surface: the furrow's shape upside down, a mound with a trough round it, the rings
running out of it at the liquid's pace. Coming **down** it punches a crater (lava's crust torn
round it) that fills back in over the furrow's time, and `liquid_splash` throws a few drops of the
stuff a little way up, fewer and lower the thicker it is (water's 4 m/s, lava's 2 m/s: 20 cm
high), glowing and cooling for lava, lying on the level when they land. Shooter's Edge finds a
plunge by every thing not a player whose origin's contents went from lava or slime to not, or
back, between two frames, the crossing found by halving the step; going out at 1.5 times a
wader's stride and coming down at 2.5 (`kPlungeMost` 3).

Not taken: stepping the liquid as a height field (a grid a body, a pass a frame) for what a few
dozen closed-form stamps give; slowing the player's own move in the thicker liquids, which the
classic game's move and its servers decide (a client that moved its player otherwise would
mispredict on every server).

## Labs (G9)

| Lab | Kind | Row | What it shows |
| --- | --- | --- | --- |
| `liquids` | picture | M30a | The share of a gale's input each liquid keeps by wavelength, the drift, the swim each gives (stroke speed, the scales, metres in 10 s), the damage over time at each immersion (lava's burns, the slimes' ticks), the radiant heat over a lava pool by height |
| `gpu-lava` | picture | M30b | A lava pool in a quarry by day, at dusk and at night; the crust's cover from 15 to 97 %; the plates close up by day and night; the flow at four moments; the heat shimmer across the lake (off, on, a moment later); three stones breaking the crust at four moments; legs wading and a body falling in, with the lamps' level; the view from under the level; both lavas; the glow table |
| `lava-audition` | sim | M131 | Lava heard: its bursts, blasts, cracks and plunge alone, a pool from its bank, from afar and from inside, a body falling in and wading on |
| `se-burn` | scenario | M30j | Start's lava pit and e1m1's slime pool from the bank: the air off and on and a tenth of a second on; a player waist deep in each and then out, at six moments and as a film; its levels as drawn; the `liquid` and `particles` passes' GPU cost with the air off, on, the haze alone, the gas alone and stirred by a burning body; the levels of the CPU half alone |
| `se-wade` | scenario | M30k | Water, slime and lava waded through, from above (the CPU twin), the furrow closing at each viscosity; on real maps a player walking through the lava and the slime with `r_wade` off and on, a film and the pass's cost; with `--things=<map>` an armour, a gib and a body let fall into the map's slime, a rail through it and a rocket on it, filmed with their sound |
| `se-q3-slime` | picture | M130 | The same cast in a Quake III map's slime, drawn by the game's own things (`--basedir`, the player's own files; nothing without) |
| `gpu-slime` | picture | M30c, M130 | The five slimes from the rim and close up; the toxic slime glowing by day, at dusk and at night; the gel seen into; one gale over three slimes; three crags mirrored in the tar, reflections off and on; the toxic slime and the gel from under the level; a body dropped in the acid, standing in it, and gone; the acid under a roof, lit to dark |
| `acid-audition` | sound | M130 | The acid heard: its one-shots, bursts near and far, and a body going in, standing and leaving, metered and written as WAV |

## Sources

The numbers above come from:

- the wind's growth rate (Plant 1982) and viscous damping (Lamb, Hydrodynamics);
- wind waves on viscous liquids (Paquier, Moisy and Rabaud 2015, 2016);
- the Bingham model;
- basaltic lava's rheology and densities (Shaw 1969; Pinkerton and Sparks 1978; the
  field measurements of active pāhoehoe flows) and its surface temperatures;
- the thermal dose and its probits (Eisenberg et al. 1975; the burn thresholds compiled in
  O'Sullivan and Jagger 2004);
- Planck's law and the analytic CIE fit (Wyman, Sloan and Shirley 2013);
- Kubelka–Munk's two-flux theory;
- thin-film interference (any optics text).

## Not taken

- **A full non-Newtonian flow solver.** A pool is drawn and swum in, not poured. Lava that flows
  down a slope, cools and stops is M30d, on the flow grid. It is not a second solver.
- **A crust made of noise.** A pattern of cells whose plates fade in and out by a clock (what lava was
  before M131) has no plate that moves, meets another or is pushed: nothing in it can react.
- **The crust simulated a pool.** One repeating lake costs the same for one pool or fifty, and from
  a man's height a tile 51 m wide is not seen to repeat.
- **Texture art.** Every look is procedural, so a game tunes it with numbers and nothing is
  painted.

## Not built yet

These are open rows in `docs/goals.md` § M30:

- viscous flow and lava that cools (M30d);
- the slimes' sound (the rest of M30f).

Shooter's Edge's own liquids (M30g) are the classic harm rows in `genres/shooter/liquid_harm.hpp`
(the ticks by level, the clock that starts again on going in, `Harm::restart`), held to Quake's
own program by the `se-dive` lab.
