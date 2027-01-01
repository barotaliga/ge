# Water and wind

The plan for water in the engine: bodies of water a game lays down in one call, the waves the
wind grows on them, things that float, people who swim, water that flows (rivers, waterfalls,
a basin emptying through a broken wall), and how all of it is drawn above and below the
surface and heard. Wind arrives with it as an engine-wide concept, because the waves are the
wind's and so are a flag, a tree's sway, a paraglider's day and a particle's drift.

The roadmap rows are M24a–M24l in [`goals.md`](goals.md); each row's status is
`goals/M24<x>.md`. This page is the design those rows build to. Every number in it is a
starting value: the row that builds it measures it in its lab and corrects it here.

Water is one liquid of many: lava, slime and any other liquid a game names are water's stuff
given a viscosity, a yield and a harm. They are in [`liquids.md`](liquids.md) (M30).

## What the games ask of it

| Game | Water it needs | Swimming | Flow |
| --- | --- | --- | --- |
| Fall Line (skiing) | Mountain lakes and ponds (open, freezing, frozen, thawing on the map's day), streams and rivers off the real faces' maps, the valley's reservoir; skimming a pond on skis or a snowmobile at speed; the view of a lake mirroring the mountain | A skier who falls in sinks slowly: clothes soaking, ski boots filling, cold water taking his strength | Streams down the mountain; meltwater; a waterfall off a cliff band |
| Shooter's Edge (first person) | Water, slime and lava volumes in a brush world; warped surfaces in the classic look and real water in the modern one | The classic first-person swim feel, to the unit: up and down by the view's pitch, slow sinking when idle, friction by how deep, the jump out at a ledge | A modern-look extra: a wall broken and a flooded room draining |
| A watercraft racer (later) | The open sea and its storm, the coast and its surf, river mouths, the wakes the craft leave and ride | A rider thrown off his craft | Rivers with current; breaking waves on a shore |
| Any game | `add_lake`, `add_ocean`, `add_river`, `add_volume`: one call each, a look chosen by name | The engine's default swimmer | A flow region round anything that should spill |

## Homes (G8)

Water and wind are generic: any genre that has weather or a lake uses them unchanged, so they
are engine modules, not a plugin. Only the tuned numbers that make one game's swim or one
world's water are in that game or plugin.

| Home | Holds |
| --- | --- |
| `engine/wind/` | The wind as a pure function of place and time: the mean, the gusts and the veer, the height profile, a sheltered plan, transient local sources (M24a) |
| `engine/water/` | No GPU, simulation code: the bodies and the one query, the spectrum and the waves, the fetch, floating, swimming, the flowing grid, the optics (the colour as numbers) |
| `engine/render/water*` | The water drawn: the surface's geometry tiers, its material, the GPU wave detail, the ripples, the foam, the caustics, the view under water, the waterline, the moving water's curtains and flow maps |
| `engine/audio/` | The water's voices: lapping, a river, a waterfall, a splash, the muffle under water |
| `genres/shooter/` (M18e) | The classic swim preset and the water levels a brush world's contents give |
| `games/fall_line/kits/skier/` | The clothed skier's swim preset: the suit and boots soaking, the skis' own float |
| `games/fall_line/kits/mountain/` | Where a mountain's water is (a real face's lakes and streams, a tarn in a cirque) and the mountain's wind as a source of the engine's |
| `games/fall_line/` | Which water a map gets, lake ice on the map's day, falling in, skimming, the bot near water, the look's tuning |

## Wind (`engine/wind`, M24a)

Today the only wind is the mountain's (`games/fall_line/kits/mountain/air`): a mean dealt by the map, three
gust sines and a veer, folded so it never blows up the slope. M24a makes wind an engine
concept with the mountain's as one configuration of it, and every digest holds: the mountain's
`wind_at` keeps its bits, read through the engine's function from a spec with its own
periods, shares and hashed phases, and the downhill fold stays in the mountain, which is the
only place that knows what a slope is.

**A wind is a pure function** `wind_at(field, p, t)` of a `WindField` (data, built once) and
a point and a time. Nothing is stepped, so a replay, a ghost, a lockstep peer and a server
all read the same air with no state to send.

- **The mean**: a speed at 10 m over open ground and the bearing it blows from.
- **Gusts and veer**: a short list of components (a period, a share of the mean, a phase
  hashed off the field's seed), summed. The default set is spread over the turbulence
  spectrum's energetic band (6–60 s); a game may lay its own.
- **The height profile**: the log law, U(z) = U₁₀ · ln(z / z₀) / ln(10 / z₀), with the
  ground's roughness length z₀ (about 0.0002 m over open water by Charnock's relation at
  moderate winds, 0.03 m over snow and grass, 0.5–1 m over forest and towns). Below z₀ the
  wind is zero.
- **Shelter**: an optional baked grid over the plan, each cell a multiplier and a turn
  (a forest, a town, a ridge's lee), read bilinearly. A cell of tens of metres: the air does
  not step at a wood's edge.
- **Local sources**: a small fixed array of transient sources the game passes in from its own
  state (a rotor's downwash, a blast, a vehicle's slipstream, a whirl), each a closed-form
  velocity field with a radius. They come from state, so they are as deterministic as the
  state is.
- **Passing bodies** (`wind/passing.hpp`, M174): the air a runner, a rocket or a thrown thing moves,
  read beside its path. The shove as it goes by is the flow round a moving ball or post. The wake it
  leaves keeps the push of its drag (half its drag area times its speed squared) and widens at a
  quarter of its own speed, so its speed falls as the two thirds power of time, and its eddies turn
  over ever slower as it widens. A game passes each body its place and velocity every frame
  (`pass_body`, `settle`) and asks at each flame (`passing_at`); the flame leans and stands up again at
  the pace of its own gas (`render::bend_flame`). Presentation only: nothing in a simulation reads it.

Readers: the waves (the mean only: a sea is grown by hours of wind, not this second's gust),
the particles and the falling snow, the clouds' drift, a body's aerodynamic drag, the trees'
sway, the sound of wind, and every machine that flies.

## Bodies of water and the one query (`engine/water`, M24b)

A `water::World` holds the water a game has laid down. **Every question anything asks of water
goes through one query**, so the physics, the swimmer, the sound and the renderer can never
disagree about where the surface is:

```cpp
water::Sample s = water::sample(world, p, t);
// s.body      which body (or none)
// s.surface   the surface's height over p at t, m (waves, flow and all)
// s.normal    the surface's normal there
// s.velocity  the water's own velocity at p: the waves' orbital motion, the current, the flow
// s.depth     how far p is under the surface (negative above it)
// s.bed       the bed's height under p (depth of the water column = surface - bed)
// s.density   kg/m³ (1000 fresh, 1025 sea); s.temperature, °C; s.optics, the look's row
```

Batch forms take spans of points so a hull's probes or a crowd's feet cost one call. The kinds:

| Kind | Laid by | Surface | Typical use |
| --- | --- | --- | --- |
| Lake | `add_lake(world, outline, level, look)` | A level plane plus its waves | A pond, a tarn, a reservoir, a pool |
| Ocean | `add_ocean(world, sea_level, look)` | An unbounded plane plus a full sea | A coast, an island, a horizon |
| Channel | `add_river(world, centreline, widths, discharge, look)` | A surface falling down a polyline, a current across it (fastest mid-stream, slowed at the banks) | A stream, a river, a canal: cheap and steady |
| Volume | `add_volume(world, hulls, look)` | The top faces of convex hulls (a brush world's water, slime and lava) | Shooter's Edge's contents; any boxed water |
| Flow region | `add_flow(world, box, cell, bed, look)` | The flowing grid's (M24f) | Water that spills, floods, empties and falls |

A body carries its look by name (`"nordic-brown"`, `"adriatic"`, … — § Colour) and its
salinity and temperature. A lake or a volume can be **woken into a flow region** when the game
breaks something that held it (§ Flowing water): the plane becomes a depth over the bed and
the grid takes over.

## Waves (`engine/water`, M24b)

**One spectrum, three tiers, and the waves you feel are the waves you see.**

- **The spectrum.** The wind's 10 m mean over the body's fetch grows a sea: the
  fetch-limited JONSWAP spectrum (a peak enhancement γ ≈ 3.3) with its significant height and
  peak period from the fetch laws, capped at the fully developed Pierson–Moskowitz sea; a depth
  correction (the TMA form) for shallow water; a directional spread about the wind (cos²ˢ,
  narrow at the peak and widening above it); an optional swell from elsewhere. **The fetch** is
  measured per point over the body's outline on a fan of rays upwind and averaged by cos weights
  (the effective fetch), so a long lake rough at its lee shore and calm at its windward one, and
  a pond grows ripples, not swell.
- **The simulation tier** (CPU, deterministic, `core/libm` only): the spectrum's energetic
  part laid as 16–32 components, cut into slices of equal weight, the energy times
  1 + (ω/ωp)² (they crowd onto the peak, so the peak is a wave train, not one sine beating
  against an octave-off neighbour, and the tail keeps enough short waves that no single one
  stripes the surface; each carries its own slice's energy, so Hs is exact) and their
  directions drawn through the spread by stratified inverse transform. Each component is a
  linear wave with its second-order (Stokes) correction, η = a·sin φ − ½·k·a²·cos 2φ, which
  gives the sharp crest and flat trough and keeps the height a function of the undisplaced
  point, so a probe never has to invert a horizontal displacement. Dispersion with depth,
  ω² = g·k·tanh(k·d), shortens and slows waves over a shelving bed, and shoaling grows them.
  This tier is what every probe, swimmer and floating body reads.
- **The detail tier** (GPU, visual only): an FFT ocean over two or three cascades that holds
  only the spectrum ABOVE the simulation tier's band, with its horizontal (choppy)
  displacement and the Jacobian of it for the foam. The GPU also evaluates the simulation tier's
  components (in 32-bit, the same formula), so a crest that lifts a boat is the crest drawn
  under it, and what the GPU adds alone is too small to lift anything.
- **The interaction tier** (GPU, visual only): a small wave-equation height field round the
  camera (about 64 m) into which bodies, swimmers, rain and splashes drop ripples; it fades at its
  rim.

Breaking: a crest steeper than about 1/7 spills; a wave whose height passes about 0.78 of the
depth breaks on the shoal; over a fresh breeze (about 8 m/s) the wind blows the tops off. Each
is a 0..1 share the foam reads (§ Drawn).

**Wakes** (M24i): a hull moving through water as a line of point sources, each a ring packet
riding out at the group speed with its crests at the phase speed, thinning as 1/√d; they add to
the simulation tier, so a rider is lifted by another's wake, and the V opens at the Kelvin
angle (about 19.5°) by itself.

**Built (M24i, `engine/water/wake.hpp`).** A ring is the deep-water answer to an impulse at a
point (the Cauchy–Poisson ring): at a distance r and a time τ after it, its local wave has
k = gτ²/4r², so its waves run out at their group speed, the long ones first, and its height is
the volume pushed aside times k/(√2 π r), times its source's spectrum exp(−k²b²/4) for a source
b m across (a body makes few waves much shorter than itself). The formula is a far field, so a
ring's first half turn of phase behind its front is faded in. `wake_trail` sets a ring off under
a moving hull each time it has run a third of the shortest wave kept, which is an eighth of the
transverse wave 2πU²/g: the DIVERGING waves run from two thirds of the transverse wave at the arms
to ever shorter toward the track, so the floor decides how much of them is drawn, and rings a third
of a wave apart are what keeps the sum from aliasing into ridges along the track (a slow hull sets
off rings closer together than a fast one). Each ring carries the beam times the draught times
the distance run, and its source is a tenth of the hull's length; `splash_ring` sets off one for
a splash. Summed, the rings make Kelvin's pattern: transverse waves curving across the track and
short diverging crests feathered outward along both arms (the `float` lab draws Kelvin's crest
lines over the plan). The arms' outer edge, where the waves fall to half their highest, is at
19.9° for a 4 m hull at 3 m/s (held within 2° by `tests/water_wake_test.cpp`), narrowing at higher
Froude numbers (15.2° at 6 m/s), as wakes measured on real hulls do. A first version kept no wave
shorter than half the hull: only the transverse waves survived, and the wake read as arcs across
the track with nothing along its arms. The rings live in `World::wakes`, each on its body, faded
over the last third of their life; `sample` adds their height, slope and orbital velocity to a
lake's or a sea's, so a float rides on them.

**Ripples as real water keeps them (2026-12-13).** A soft source's spectrum exp(−k²b²/4) has one
peak, so its ring is one smooth swell about four times its source across, never a train of crests:
a player's splash read as a single bulge of glass. A splash, a hand or a drop has a SHARP edge,
and an edge's spectrum falls off slowly ((1 + k²b²/2)^−3/4, `Ring::edge`): its ring is a train,
the long waves ahead and ever shorter ones behind, as filmed splashes show. Real pool water damps
its ripples through the surface film far faster than molecular viscosity would (each wave by
exp(−2νk²τ), `Wakes::viscosity`, `kPondViscosity` 3e−5 m²/s: a 5 cm ripple gone in about a second,
a 30 cm wave lasting half a minute), and a ripple steeper than about a tenth spills into capillary
roughness (`Wakes::steepest`). A game that draws short ripples sets `Wakes::shortest` to a few
centimetres; the surface still drops those its pixels cannot show. A SWIMMER is no hull
(`swim_strokes`): the old trail took a player swimming at 5.6 m/s for a boat, whose transverse wave
2πU²/g is 20 m long, and drew it as one long swell under the camera. A body makes no bow wave longer
than itself (past its hull speed √(gL/2π) it rides its own), and the most a swimmer leaves is his
hands going in on each side in turn and his kicks, at a cadence that rises with his speed: a lane of
short crossing ripples. Coming in, the crater's far-field waves carry a share of its water
(`kWaveShare`, the rest goes up the jet). The spray (`render/water_stream.hpp`)
is many fine drops streaked by their motion, gone as they come back down, every few of them setting
off a small ring where it lands; a game chooses to throw it. The crater leaves no foam (a patch of it was
drawn and taken out: the owner, 2026-12-24): a body going in is the dip and the rings. The Quake games set all of this
(`games/shooters_edge/client/world/world_extras`); Fall Line keeps the defaults until it wants them.

**A body through the surface (M24h2, `engine/water/entry.hpp`).** A body that falls in is answered
by its own size: `entry_of` takes its mass, volume (so its density), its footprint in the surface
and its velocity, and returns one ring, a crater on it, and the spray's numbers; nothing is
stepped on a grid and nothing is kept but the ring, so it costs the same as a splash and only what
is seen of it is evaluated. From the kinetic energy E = ½mv² down through the surface:

- **The crater.** A hemisphere of water of radius R lifted to the surface stores πρgR⁴/4; a share
  (`kCraterShare`, 0.35) of E goes into it, so R = (4·0.35·E/πρg)^¼, never narrower than the
  body's footprint. Its depth is 0.6R times the square root of the body's density over the
  water's, held between a half and one and a half (a dense body carries on down, a light one bobs
  up). Its shape is (1 − ρ²)e^(−ρ²) with ρ = r/R, a cavity with a raised rim that moves no water;
  it opens and closes over 2√(R/g) s, then the closing throws a jet up the middle, 0.6 of the depth
  high and a third of the crater across, up and down ballistically. It is the ring's near field
  (`crater_height`), added by `ring_height` and `wake_at` and drawn by the water pass in the same
  formula, so the drawn cavity is the one a float drops into.
- **The rings.** The waves are the far field of the cavity's volume (⅔πR² times its depth), set
  off over a source as wide as the crater, so a heavier or faster body throws longer, higher
  waves and a pebble short ripples.
- **The spray.** A crown of drops round the rim at up to 0.8 of the entry speed (two drops a
  joule's square root, 8 to 160) with a little mist, and the jet's column of drops when the crater
  closes (`render/water_stream.hpp`'s `entry_spray` and `jet_spray`). A body coming out sets off a
  ring of its volume's share and a curtain of drops, no crater. Shooter's Edge throws none of
  these drops, for a body or a shot: in its pools they read as sparks, so there a splash is its
  crater and its rings.
- **Running in.** A body moving across the surface pushes the water ahead of it rather than
  dropping into it. Its angle off the vertical, a, leans the ring by 0.75 sin a toward where it is
  going (`Ring::lean_x`, `lean_z`): everything the ring does is multiplied by 1 + |lean| cos φ,
  φ from that direction, so the waves ahead are higher, those behind lower and the crater's rim
  piled up in front. A cosine round the circle sums to nothing, so the lean moves no water. The
  crater is drawn out along the run by what the body covers under the surface while it is open
  (0.4 of its speed across over that time, at most 1.5 radii: `Ring::reach`), an ellipse centred
  half that ahead, and the waves are set off from its centre. The crown is denser, taller and
  flung on ahead (up to 0.6 of the speed across). The crater's size still comes from the speed
  down; the drops count the whole energy. Oblique impact studies show the same picture: the splash
  curtain is higher and faster on the downstream side, and the cavity is drawn out along the path.

Dropped from 2 m (6.3 m/s) into still water, the `gpu-plunge` lab's table: a 50 g pebble opens
0.08 m and sends 0.1 cm waves 2 m out; a 20 kg crate (it floats) 0.37 m, 1 cm; the 90 kg player
0.53 m, 3.3 cm; a 400 kg boulder 0.77 m, 7.6 cm. The player jumping in off a bank in the classic
move enters at 10.8 m/s down and 10 m/s across: a crater 1.4 m across drawn out to 2.45 m
along his run and 0.42 m deep, 160 drops, a lean of 0.51, waves of 10.4 cm 2 m ahead and 4.0 cm
2 m behind (6.2 and 1.8 cm at 5 m). A grid simulation of the surface (a height field stepped by the wave equation, or a
convolution of the ripples) was not taken: it costs a grid round every splash every frame, has to
be absorbed at its edges, and the rings already carry the waves out at the right speed for any
length (§ Not taken).

## Floating (`engine/water/float`, M24c)

A floating body is a set of **probes**: spheres (or boxes) with a volume each, fixed in the
body's frame. For each probe at a step: the submerged share from `sample`'s depth, the buoyancy
ρ·g·V_sub at its centre, a drag against the water's own velocity (linear at low speed,
quadratic above, by the probe's area), an entry slam on the step it first wets, and an added
mass share. The function returns the force and the torque about the body's centre; the caller
integrates its own body, so a sled, a hull, a log, a crate and a soldier all float through the
same code. **Planing** probes carry a flat plate's lift by speed and trim (Savitsky's method in
its simplest form), so a fast snowmobile or a skier at speed skims a pond and slows into it.
Every probe that wets or breaks the surface reports a **splash event** (where, how fast, how
big), which the renderer's particles and ripples and the sound read.

The checks: a box of density 500 kg/m³ floats half under; a body's heave period matches
2π·√(m / (ρ·g·A_waterplane)) within a few per cent; energy decays and never grows.

## Swimming (`engine/water/swim`, M24d)

**One swimmer model, two regimes, tuned per game by one struct.** A game picks a preset or
writes its own; everything a swimmer is lives in `SwimSpec`, with units.

The swimmer is sampled at three heights (feet, waist, eyes) into an **immersion level**
0–3 (dry, wading, swimming, under). The level drives friction, control and breath.

- **The kinematic regime** (the classic first-person feel): velocity-driven, frame-rate
  independent on the fixed step. The wish direction includes the view's pitch (and up and
  down keys); the wish speed is scaled (the classic 0.7 of the run speed); an
  acceleration toward it and a friction scaled by the immersion level; when there is no input
  the swimmer **sinks at a slow fixed speed**; at the surface a jump out onto a ledge in front
  ("the water jump") lifts him over the lip. No buoyancy, no drag curves: the numbers are the
  feel. `genres/shooter` holds the classic preset (M18e) and its lab holds its trajectories to
  the recorded ones.
- **The body regime** (physical): force-driven through the same probes as floating. The body's
  density against the water's (a person with air in the lungs floats just barely), what he is
  wearing, the cold, his stamina:
  - **Clothes and gear**: each garment has a dry mass, a water capacity and a soak rate, and
    traps air that escapes over the first minutes. A dressed skier floats a little at first,
    his jacket holding air, then the suit soaks, the boots fill (a ski boot holds about a litre
    and a half) and his net buoyancy goes negative: **he sinks slowly** unless he swims, and
    swimming is weak in a soaked suit (drag area up, stroke thrust down). The skis are the
    game's to take off and float (a float of their own, M24c).
  - **The cold**: the water's temperature drives cold shock (the first minute: the gasp, no
    breath held, stroke control poor), then swim failure as the limbs cool (in water near 0 °C
    within about ten minutes of real swimming), then exhaustion; the game decides what each
    stage costs (damage, death, a rescue).
  - **Breath**: the air held and how it runs out by effort and cold shock; the game decides
    what drowning does.
  - **Climbing out**: a ledge test against the game's own collision through a callback, since
    the engine does not know the world's solids.

Presets: `water::default_swimmer()` (a person in a swimsuit in temperate water), the classic one
in `genres/shooter`, the clothed skier in `games/fall_line/kits/skier`. The swimmer emits the same splash
events as a float, plus strokes and breaths for the sound.

The body regime treats the swimmer as an upright column of his own height (eyes plus 12 cm),
submerged by the share under the surface, with the lungs full while a breath is held, at their
residual once it is gone and between at the surface. What it gives, measured by the `swim` and
`skier-swim` labs: a swimmer in a swimsuit treads water with his eyes a few centimetres out;
lying still, his breath runs out in about a minute (about 20 s in 2 °C water, the cold shock
draining it three times faster) and he sinks at about 0.65 m/s. A dressed skier through the ice
of 1 °C water floats on about 23 kg of trapped air, soaks about 9 kg into his clothes, has his
eyes under for good after about two and a half minutes lying still (five and a half swimming
up) and is metres down a minute after his breath is gone. Swim failure comes at
`failure_time(T)`: ten minutes at 0 °C, about half an hour at 5, nearly two hours at 10.

## Colour (`engine/water/optics`, M24e)

**Water's colour is what is in it**, so a look is stated as constituents and the colours are
derived, once, from the physics of light in water. Both the surface and the view from below read
the same coefficients, so a lake's colour from the shore and its fog under water cannot drift
apart.

| Constituent | Does | Stated as |
| --- | --- | --- |
| Pure water | Absorbs red strongly and blue barely: the blue of deep clear water | Built in (absorption per band from the measured spectrum: about 0.35 /m in the red, 0.06 /m in the green, 0.01 /m in the blue) |
| Dissolved organic matter (the brown) | Absorbs blue hardest, falling off exponentially toward the red: tea-coloured forest lakes | Its absorption at 440 nm, a_g(440), /m, and the slope (about 0.015 /nm) |
| Phytoplankton (the green) | Absorbs blue and red, scatters: green water | Chlorophyll, mg/m³ |
| Suspended sediment (the milk) | Scatters strongly, absorbs a little: glacial turquoise, a muddy river | Mineral mg/L and its tint |
| The bed | What shallow water shows through it: white sand gives turquoise | Albedo and the depth it lies at |
| Bubbles | White in surf and below a waterfall | From the foam and the flow |

Everything is computed spectrally, every 10 nm from 400 to 700 nm, and only then made a colour
(the CIE 1931 observer under daylight, in linear sRGB). The absorption a, the scattering b and
the backscattering bb are the sums of the parts above, with c = a + b, and a strongly forward
phase function (Henyey–Greenstein, g ≈ 0.9) for the particles. Daylight dims under the surface
by the diffuse attenuation Kd (from a and bb, the sun 30° up). The water-leaving colour over a
bed at a depth comes from a semi-analytic shallow-water reflectance model: the deep water's own
reflectance, set by u = bb / (a + bb), blended to the bed's albedo as the light's two paths
through the depth attenuate. Under water a view looks through a veil of the water's own
upwelling colour, a target fading into it as exp(−c·d), and a black target is lost at 4.8 / c
(c weighted by the eye's photopic response). The renderer reads `water::Optics`: each
coefficient averaged over a red, a green and a blue band, the deep colour, the veil, the bed and
the visibility. A body's optics are derived once, when it is laid.

Presets, each a row of constituents (not of colours): `"nordic-brown"` (a forest lake rich in
dissolved organic matter, a_g(440) of several per metre: amber shallows, black depths),
`"nordic-clear"` (a mountain lake above the tree line), `"baltic"` (green-brown brackish),
`"adriatic"` (an oligotrophic sea, clear and deep blue), `"tropical-shallows"` (low everything
over white carbonate sand: turquoise), `"glacial"` (rock flour: milky turquoise),
`"algal-pond"`, `"muddy-river"`, `"pool"`, and the brush world's `"slime"` and `"lava"` (lava is
not water: an emissive look on the same body kind, whose damage is the game's). A game states its
own water as a `water::Constituents` on the body's `Stuff::water`. Each named look carries the
band of visibility such water has in the field, and the `water-colour` lab fails a look whose
derived visibility leaves it:

| Look | Visibility (m) | Field band (m) |
| --- | --- | --- |
| `nordic-brown` | 1.58 | 0.5–3 |
| `nordic-clear` | 8.6 | 5–15 |
| `baltic` | 2.58 | 1.5–6 |
| `adriatic` | 23.3 | 15–40 |
| `tropical-shallows` | 21.9 | 15–40 |
| `glacial` | 2.75 | 1–5 |
| `algal-pond` | 0.45 | 0.2–1 |
| `muddy-river` | 0.12 | 0.05–0.3 |
| `pool` | 41.4 | 25–80 |
| `slime` | 0.13 | 0.02–0.3 |
| `lava` | 0.05 | 0–0.1 |

## Flowing water (`engine/water/flow`, M24f)

**Two tiers.** A **channel** (§ Bodies) is a river or a stream as a steady profile: cheap,
enough for most of a map. A **flow region** is simulated: the shallow-water equations on a
uniform grid over a bed, for water that has somewhere new to go.

- **The scheme**: a finite-volume Godunov scheme: each face's flux of mass and momentum by the
  HLL Riemann solver over the hydrostatic reconstruction (each side's depth taken over the
  face's higher bed, with the matching pressure correction), so still water over any bed stays
  still to rounding, wet fronts run onto dry cells at their characteristic speed, and the
  momentum is carried with the water (a front is not held at √(g·h)). Manning's friction and a
  game's own loss term act implicitly. Sub-steps keep the CFL condition at 0.4
  (Δt ≤ 0.4 Δx / (|u| + √(g·h))).
- **Exact mass**: a cell's water is an integer count of quanta (10⁻⁹ m³); each face's flux
  becomes quanta, a cell's outflow is scaled down to what it holds, and the same quanta leave one
  cell and enter the next, so nothing is made or lost in any pass. The books (start + added −
  drained = now) balance to the quantum in every lab and test.
- **Threads**: the passes run on bands of rows (`core::parallel_bands`); each pass reads only
  the state the previous pass finished, so one thread and eight give the same bits
  (`FlowSpec::workers`).
- **The bed** is a height per cell, from a heightfield or a brush world rasterised to column
  heights; walls are bed raised to their top. **Breaking a wall is lowering its cells**: the
  water behind it pours through, the basin empties at the rate its head allows, and the flood
  spreads over whatever is downhill. A lake or a volume woken into a region starts from its
  level over the bed.
- **Sources and sinks**: springs and inflows with a discharge (`Source`), drains with a hole's
  area and discharge coefficient emptying by Torricelli's law (`Drain`), and edges left open
  (`FlowSpec::open`, a bitmask of the four sides) that let the water out of the region; every
  other edge is a wall.
- **Waterfalls**: where the flow leaves a lip (the bed dropping much more than the depth, at
  speed), the water leaves the grid as a sheet on a ballistic path from the lip's velocity and
  re-enters where the path lands, after its time in the air, so the mass is held across the
  fall. The sheet's path, width and discharge are what the renderer's curtain and mist read.
- **Coupling**: the region's surface and velocity are what `sample` returns inside it, so
  floats drift on the current and swimmers are swept.
- **Limits** (stated, not hidden): it is 2.5D. One water column per cell: no water over water,
  no flooded overhang; a building's floors are separate regions joined by sources and sinks
  where water falls through a stair or a hole.

The checks (`tests/water_flow_test.cpp`, the `flow` lab), measured:

| Check | Law | Measured |
| --- | --- | --- |
| Dam break on a dry bed | Ritter's analytic solution | 0.015 m rms at 5 s, 0.011 at 10 s, 0.005 at 20 s; the front's thin tip at 206 m against 225 m at 20 s (a first-order scheme smears the tip) |
| A tank's drain | Torricelli, Q = Cd A √(2 g h) | within 1% at every head |
| A breach in a basin's wall | the weir, Q = C b H^1.5 | the power 1.49, the coefficient 0.78 of the broad-crested weir's |
| A river over a 6 m cliff | the sheet's ballistic arc | 2.00 m³/s in, 2.00 m³/s carried by the sheets, landing 13.75 m out (1.75 m beyond the lip) |
| Still water over a rough bed | at rest | speeds under 10⁻⁶ m/s after 10 s |
| The books | start + added − drained = now | to the quantum, through springs, drains, open edges, falls and tier changes |
| Threads | one against eight | the same bits |

## The living sheet (`engine/render/water_sheet.*`, `water_net.wgsl`, `water_plan.*`, `water_dapple.wgsl`, M128)

One simulated surface round the eye that everything drawing water reads: the surface from above
and from below, the light on the bed, the shafts, the light on the walls. It replaces the waves
summed by every pixel, the wakes' maps and the focusing worked out from the waves' curvature. A
pixel no longer adds up waves; it looks the surface up.

- **A sheet is the water of one level** (`WaterSheet`): a pool a bridge cuts in two is one water, and
  a wake crosses under the bridge. The four levels nearest the eye that may be seen have one each
  (`kWaterSheets`); a body past them reads the sea of another's.
- **Two scales, each a torus that never scrolls**: 256 x 256 texels of 4 cm (10 m) and of 18 cm (46 m,
  up to 184 m on open water: `WaterSheet::wide`), read as one, the wide past the fine's window.
  Two finer tiles hold the ripples of 4 to 12 cm.
- **A step is exact, whatever its length** (`water_sheet.wgsl`): the field goes into waves (a radix-4
  FFT in compute), each wave turns by its own frequency (gravity, surface tension and the depth:
  w^2 = (g k + T k^3) tanh(k h)), and back. Nothing can blow up, a frame takes one step at any
  frame rate, and long waves outrun short ones as they do. The sea is a sum of the whole
  spectrum known at any moment (its clock goes round in 256 s); the field kept is only what the
  walls and the bodies in the water add to it.
- **The walls turn waves back** (`water_plan.*`): the water's outline at its level is traced from
  the bodies' hulls (faces two bodies share are no wall) and baked to the nearest wall a texel;
  before a step every texel past a wall takes the water's mirror image across it. So a ring
  leaves a wall as its reflection, bends round a pillar and stands in a corner. A sheer wall gives
  back 92 % of a wave, a shore 15 %.
- **A ring is set off once.** The game hands the same rings as before (`set_water_wakes`); each goes
  into the field at its own age and is never looked at again. Forty swimmers cost what one does.
- **Rain** goes into the ripples' tiles.
- **The light is thrown, not derived** (`water_net.wgsl`): the light through each fine texel is moved
  by the slope there, a quarter of it down through the water and twice it up off the surface, and
  gathered where it lands, on eight depths (0.35 to 7.5 m) and four heights (0.3 to 3.2 m). So
  the net has folded threads and knots, a splash throws a running ring of light, and the mean stays
  1. A depth past a wave's focus would blur it; each depth takes the surface eased to the waves
  that focus about there (`focus`), so the net's cells grow with the depth and its threads stay
  threads. `net_under`, `net_over` and `net_shaft` read it.
- **Past the window, the sea's light alone.** The fine window is 10 m of water, a torus: past it the
  net comes round again. The sea may (nobody sees a tile in it), a swimmer's ring may not: it stood
  on the bed ten metres from the swimmer, as sharp as the one over them. So while a ring runs on a
  water wider than the window, the same twelve slices are thrown once more by the sea alone, on
  texels twice as wide (`cs_throw_far`: each holds four of the fine ones' light, as soft and as
  bright as the near net with no smoothing), and every reader fades into those at the window's rim
  (`net_taps`). A pool inside its window, or one nothing stirs, pays nothing.
- **The dapples** (`water_dapple.wgsl`): the light a pool throws on the walls and the ceiling round it,
  up to 5 m over the level, drawn before the bodies as the box of air over the pool it can
  reach, its far faces, and only where the scene stands inside it. Not drawn with the eye under
  water. It multiplies the wall's own light, and a thread, however tight, lifts it by half at
  most (`kDappleSoft`): a cave by a torch glints, it does not sparkle. Off at a key light of none.
  One box is drawn a level, round every body of it in view (`WaterGpuBody::room`): a cave's water is
  many bodies, and a wall lit once for each was lit eight times over.
- **The room is a light too**: where no sun reaches the water, the key light is the room's
  (`kRoomKey`), so an indoor pool has a net on its bed. Its water is too still for one of its own:
  the sea's slopes alone, never a swimmer's rings, bend its light up to `kHelp` (30) times as far,
  and it throws no shafts (only a sun's beam does), so a dive indoors costs no march.
- **Only where light comes in** (`plan_roofs`, `water_plan.hpp`): a body whose top another body's
  water or the map's rock lies on is a flooded passage, not a surface, and no light is thrown
  through what is no surface. The sheet's window keeps, a texel, the height a passage's roof starts
  at (`roofs`), and every reader of the net asks it (`light_reaches`): a tunnel has light at its
  mouth and none inside.
- **A cut** (the first frame, a clock that jumps by over a second): the last second's rings run up
  in ten steps, so one frame looks as the thousandth. The same clock and rings give the same
  picture at any frame rate; a step of a different length moves a ring by nothing measurable
  (`render_water_sheet_test`).
- **Only what is seen is worked out.** The light is thrown on the depths the pool has, on the
  heights where dapples are drawn, and for no other water when the eye is under one (`slices_of`);
  no pool behind the eye's own water steps unless its opening shows. Frames shorter than 1/65 s
  share a step (`kSheetPace`), and those shorter than 1/40 s a throw of the light and a step of the
  levels behind the nearest (`kNetPace`), so a fast machine does not pay a simulation a frame.
  Every step, its light and its mips run in one compute pass, three mips a dispatch.
  A step's waves take three dispatches: the walls' mirror and the rows' transform (`cs_walls`), two
  opposite columns there, turned and back (`cs_waves`), the rows back (`cs_rows`).
- **Water nothing stirs is not stepped.** A level with no waves of its own whose last ring is long
  gone (30 s for a pool between walls, 120 s for open water: `kStillAfter`) runs no transform until
  the next ring, a level more than 10 m off steps at up to 25 a second (`kFarPace`), and a pixel
  reads the ripples' tiles only where rain or wind put something in them.
- **Drawn for less** (`WaterQuality::reflect` off): steps at up to 45 a second and light at up to
  25, a near wave read by one tap instead of a spline's four, one ripple tile of the two.

What it does not do: a wake past the wide window is not drawn, a ring throws its light only within
the fine window (4 m round the eye whole, gone by 4.7 m), the sea's own net repeats every 10 m, and
the game reads nothing of it back: what floats and swims asks `water::sample`, as before.

## Standing water (`engine/water/standing`, M143)

A sheet of water held upright in a frame, as a teleporter's is. It is its own small simulation, not a
body of `WaterWorld`: nobody floats or swims in it, and it pushes nobody.

- **Waves**: one height field for both faces (a dent in the front is a bulge at the back), a wave equation
  with a pull back to flat at a fixed 120 Hz; the frame turns the waves back; slow breaths of its own keep
  it alive.
- **The reach**: from `sees` metres the water swells toward a body; over the last metre arms rise round the
  body's outline, sway, and lean in over it. Each body's hold runs after its distance on a loose spring, so
  the arms lag, overshoot and let go with a ring.
- **The splash**: a crown (`StandingCrown`, a ragged wall that opens and sinks, then a jet from its middle)
  and drops off its points. A drop flies out, slows, and is drawn back into the sheet, where it makes a
  ring.
- **Round** (`StandingWater::round`): the sheet's left and right edges are one, so rings, arms, crowns and
  drops run on over the seam; a column's water.
- `standing_field` (`standing_field.cpp`) gives a drawer height, slopes and lean a cell, the arms and crowns
  from tables made once a frame (`docs/perf.md` § A teleporter's water on the processor); `render/portal_water.hpp` draws it
  (`docs/rendering.md` § Portal water).

## Drawn (`engine/render/water*`, M24g–M24i)

**Built (M24g, `engine/render/water.hpp`).** Two passes after the opaque scene, the sky and the
cloud, before the particles and TAA-U: `water.copy` copies the frame's colour and depth (the
water reads what lies behind it; only when some of a body shows, `render/scene_copy.hpp`), and `water` draws every body, testing and writing the depth.
With no body shown both rows run empty. What it draws:

- **Geometry**: `WaterDraw::levels` nested squares of 64 quads round the eye, each snapped to
  twice its spacing and morphed into the next at its seam, the last level's rim pushed out to
  the horizon, every vertex clamped into the body's box; a lake's shore is where the ground
  stands over the water, feathered over its last 15 cm of depth. A lake is drawn only inside
  its SHORE'S MASK (`shore_mask`: its outline filled on at most 1024 texels a side over its box,
  grown a texel all round), so a box that takes in lower ground beyond the shore (a valley below
  an outlet, a lake's neighbour) leaves it dry.
- **Waves**: the simulation's own components in the same second-order formula, so the drawn
  crest is the one a float rides (the `gpu-water` lab reads it back: 0.8133 m drawn against
  0.8139 m simulated). A vertex keeps a component at least four of its level's spacings long; a
  pixel sums the slopes of the simulation's own components at least four pixels long and reads
  every shorter wave, the rings and the ripples off the living sheet (above).
- **The light**: Fresnel (Schlick, 2 %) between the mirror and the water seen into. The mirror
  is the opaque scene along the reflected ray, marched in screen space through the depth copy
  (a march that leaves a side goes on along the edge's column), else the sky's own model. Under a
  roof, where the march finds nothing, and in place of the march with `WaterQuality::reflect` off,
  a GLANCE (`glance_scene`, six long strides) takes the last thing the ray stood in front of, so a
  pool with no mirror shows its room's walls and dark corners, never one flat tone. Looking
  down, where the water mirrors a twentieth or less, one look at the picture's top edge stands in for the
  six (`glance_room`). The view up
  out of the water with no `up` view of its own falls back the same way. NOTHING OFF THE SCREEN
  (`WaterQuality::screen` off, a competition's rules): the finished screen holds the players, the
  rockets and the items, so neither the march nor the glance is read for what the water MIRRORS;
  the room's cube (`set_water_probe`, the level alone) stands in, else the walls and the sky, and
  from under the water, where the cube is not bound, its own light. What is seen through it stays. The
  water seen into is the scene behind, bent by the normal, dimmed over the view's path and the
  light's way down to the bed by the body's optics, over the light the water itself sends
  back. The sun's glitter is Beckmann over every slope the pixel cannot resolve (the components
  it dropped, the spectrum's tail past the detail band, a calm surface's own ripples), so the
  far water glints as a broad path and never shimmers. A body's own glow (lava) is added.
- **In a game**: Fall Line's frame owns one `Water` and takes bodies by `add_water`, and draws
  every lake a game laid on its map (`app/lakes.hpp`, § Fall Line's tarn); the `lake` lab digs
  a tarn of its own into a seed's race map, low in the valley, for the water's own looks.

**Built (M24g2, part: the foam and the wet shore; `foam_of`, `water.wgsl`'s `foam_at`,
`render/water_shore.wgsl`).**

- **Whitecaps from the Jacobian.** The waves are drawn as heights, but water moves sideways
  too: a component's choppy displacement is (k / |k|) a cos(phi), and where the Jacobian of that
  motion falls under a threshold the surface is folding over itself and breaks white. The laid
  components fold, and so do the detail band's down to 1.5 m (`kFoamShortest`, faded in from 3 m),
  so the whitecaps are the short steep waves breaking where the long ones' crests carry them. The
  threshold is set from the sea's own wind, never by hand: `water::wind_of` reads the wind back
  off the sea's height and period (the growth laws inverted), `water::whitecap_cover` gives the
  share of the face white at that wind (3.84e-6 U^3.41: 1 % at 10 m/s, 10.6 % at 20), and the
  Jacobian's trace, Gaussian of variance sum (k a)^2 / 2, is cut where `kFoamActive` (0.15) of
  that cover is breaking now; the rest of the cover is the trails.
- **The history is the waves' own past.** A patch of foam stays where the water carried it while
  the crest that made it runs on, fading over about two seconds. Rather than keep a texture of it
  from frame to frame, each pixel looks back at ten moments 0.3 s apart over the last three
  seconds, at the places the surface's drift (3 % of the wind, downwind) brought its water from,
  and keeps the strongest fold or surf it finds there, faded by its age. So the foam is a pure
  function of the place and the clock: right on a lab's first frame, after a cut and after a
  replay's seek, the same on every machine, with no texture to reproject as the eye moves. A
  pixel wider than a sixteenth of the folds' wavelength takes the cover's mean instead.
- **Surf by the depth.** A wave over 0.78 of the depth under it breaks (the simulation's
  `breaking_at`, eased in from 0.6 of that), the depth read off the opaque depth copy under the
  pixel; its foam is kept and drifts the same way, so white water rolls in and lace trails behind
  it. A line of foam lies where the water laps the shore, as wide as the sea's height asks. A sea
  under 15 cm Hs (a tarn's chop) laps without breaking white.
- **Lace, never a sheet.** The share is cut into ridges of noise at two sizes carried with the
  drift: threads round holes that open as a patch fades. A pixel too wide for the threads takes
  the share as its mean, so far foam whitens evenly and never sparkles. Foam is lit as a white face
  by the sun (or the moon), the sky and the lamps.
- **The shore's wet band.** In the "water" pass before the bodies, a full-screen triangle per body
  multiplies the frame's colour: every opaque point a little over the level and near the water
  (the shore mask's ramp: past the outline its texels fall from 127 to 0 over `kShoreReach`, 12 m)
  is darkened by up to 30 %: fully up to a quarter of the run-up (0.03 m for a calm lake's lap
  plus 0.7 of the sea's Hs), fading to nothing at 1.3 of it, and fully where the waves run up it
  now (their height there carried up the beach by half again). The water darkens its own bed the
  same in its last 30 cm, since the copy it reads was taken before the band: no dry seam shows at
  the waterline. A body with no outline wets nothing past its box.
- **The foam is OFF by default.** `WaterDraw::foam` is false: the owner did not find the foam nice
  looking, so no game draws it until its look is reworked and signed off; a game or a lab turns it
  on per body. `wet_band` is on. The `gpu-water` lab's `whitecaps`, `foam-trail`, `surf` and
  `surf-night` views turn the foam on (and draw the same view without it), and it fails when the
  gale's whitecaps whiten under a quarter of the law's cover.

Not built yet (M24g2): the lake shore mesh,
the reflections over the Hi-Z pyramid with a probe behind them, and the stops on the quality
ladder with the pass priced. (The caustics are built since M24h3 and the rain's rings since M36d,
below; the channel's ribbon and the flow region's grid since M24i.) The plan for all of it
follows.

The water is a pass in the frame's table after the opaque geometry (it reads the scene's
colour and depth) and before TAA-U. All of it runs on GPU-less Linux on the software adapter,
so every view is a lab picture.

**The surface's geometry.** The ocean: nested square rings (the clipmap's layout) whose
lattice is snapped to the coarsest cell, so no vertex slides over the waves as the camera moves
and the surface does not swim; the far rings run to the horizon. A lake: its shore
triangulated once and the waves per pixel (a lake of square kilometres is a few hundred
triangles). A channel: a ribbon down its centreline. A flow region: its grid, heights uploaded
each step.

**The material**, per pixel:

- **Reflection**: Fresnel (Schlick at n = 1.333: 2 % looking straight down, nearly all at
  grazing) on the wave's normal; screen-space reflections over the Hi-Z pyramid, falling back
  to the sky and the far scenery from the frame's sky tables and the horizon (a calm lake
  mirrors its mountain).
- **The sun's glitter** at every distance: the slope variance of the waves too small for the
  mesh or the pixel is folded into the specular's roughness (filtered from the spectrum), so the
  far sea glints as a broad path instead of shimmering, which also keeps TAA-U steady.
- **Refraction and the body's colour**: the scene behind the surface bent by the normal, dimmed
  and tinted by the optics over the path's length through the water, plus the light the water
  scatters itself (§ Colour); light through a thin crest with the sun behind it.
- **Foam**: whitecaps from the Jacobian (the surface folding), kept and decaying in a texture
  so a crest leaves a trail; surf by the depth and the breaking share; foam where flow diverges
  and below a fall; as lace (a tiled pattern read to the share, with holes), never a white
  sheet.
- **Caustics** on the bed and on anything under the surface: the light focused by the waves,
  computed each frame from the surface's normals (the refracted grid's area ratio).
- **The shore**: the bed darkened where the waves run up and wet it, and the water
  feathered into the ground by depth so no edge is a contour line.
- **Rain** rings and a rougher surface under a shower.

**Moving water** (M24i): rivers' normals scrolled by a flow map in two phases (so the texture
never stretches), faster mid-stream; the waterfall's curtain along the sheet's path with
streaks running down it, mist and spray from the engine's particle pool, foam where it lands;
splashes from the splash events; wakes.

**Swimmers, waders (M24m) and falling bodies** (Shooter's Edge's `swim_extras`, every classic game): each
figure near a pool (a player, the local player's own unseen body, a bot, a monster, a limp body
following its ragdoll) is a box each frame. Its feet crossing the level as it falls or leaps throw an
entry (`entry_of`: the crater and its ring) sized by its mass and speed; swimming with its head out
it leaves the rings of its strokes (`swim_strokes`), and treading water it sets a small ring off
about once a second. **Whoever stands on the bottom in water no higher than his waist is no
swimmer**: the water rings at his STEPS alone (`step_extras`), one ring where each foot comes down,
larger the faster and the heavier he is and smaller from deeper, one larger ring for a leap that
ends there, none while he stands. Which foot lands where is `genres/shooter/footfalls.hpp`'s, read
off the pose drawn (`kits/morph/feet.hpp` finds any model's feet, two or four, so no game or
borrowed model needs a table), off the game's own footstep sounds for the player whose eyes the
picture is seen from, and off a person's stride where neither is told. Whether he stands at all
is asked of the map (`kits/bsp/floor.hpp`: a small box let down through brushes and curved patches),
so a slope or a beach counts as floor in every game. The rings go to every pool of the same level within 4 m, so a
wake crossing from one face of a pool to the next is not cut at the seam.

**Built (M24i, `engine/render/water_stream.hpp`).** The water pass draws a body's wake rings
with its waves: they are set off once in the living sheet (§ The living sheet), and the vertices and
the pixels read that. After the still bodies
it draws the moving water, built on the CPU each frame from the simulation: a channel's ribbon
(nine vertices bank to bank every metre down its line, on the surface `sample` reports), a flow
region's wet cells, and every falling sheet as a curtain along its ballistic path from the lip to
where it lands. The surface's ripples are read through a flow map in two phases (1.6 s a cycle),
rougher where the water runs faster; foam is lace cut to a share that rises where the water runs
fast and shallow, where the flow is supercritical and round where a sheet lands. The curtain is
aerated white with streaks running down it at the sheet's speed, lit as a face tipped up to the
sky so it reads white with the sun behind it. `waterfall_spray` throws about 60 drops a second for
every m³/s landing (six in ten a fine mist that drifts, the rest spray), and `splash_spray` a
crown of drops for a splash, both into the particle pool (`render/particles.hpp`) off the
caller's `core::Rng`. The still and the moving water share one light,
`render/wgsl/water_light.wgsl`'s `shade_water`.

**Built (M24h, `engine/render/underwater.hpp`).** When the eye is under a body's level and inside
its box (`Water::eye_under`), the `water.under` pass redraws the frame from the water's copies:
the scene fades by the body's beam attenuation into its veil (`Optics::veil`, lit by the day
dimmed over the water above the eye), what stands under the surface lit by the day dimmed on its
way down; the bare eye's blur by distance; a ray that meets the surface first sees the world above
within Snell's window (48.6 degrees round straight up, measured 48.9 off the `gpu-underwater`
lab's picture) and the water mirrored past it; the eye adapts to the dark (the picture lifted up to
six times so the veil reaches `adapt`, but never by more than the light the water over the eye has
taken, so the view under the surface is never brighter than the same place seen from over it); the wobble and a flat tint. The four presets below are
`underwater_look`'s; a game sets `Underwater::look` (Fall Line's frame owns one). Since M24h3 the
surface itself is the water pass's own underside (below).

**Built (M24h2, `engine/render/underwater.hpp`, `engine/render/wet_lens.hpp`).** THE WATERLINE:
the lens is a plate `waterline` m tall (0.12) across the screen's height, so an eye within that of
the surface, under it (`eye_under`) or just over it (`Water::eye_near`, within
`kWaterlineBand`), sees the picture split where the plate crosses the water. Each pixel's point on
the plate is tested against the surface there: the plane through the surface at the eye tilted by
its slope (`Waterline`, the caller's `water::sample` at the eye, rings and crater included, or
the flat level), lapping a centimetre; under it the view under water from that point's depth, over
it the frame as drawn, and a dark meniscus a few pixels wide on the line; the pass blends by the
share under, so the dry pixels are left alone. THE LIGHT IN THE WATER comes from above: the veil
is brighter looking up than down (three times, between the nadir and the zenith). THE SUSPENDED
MATTER: specks fixed in the water, drifting a little, found per pixel on six shells round the eye
from 0.1 to 1.6 m (each a hashed grid of cells holding at most one speck, faded in and out as the
shell moves through it, so none pops), lit by the light in the water and fogged over their own
distance; their share is the look's (`motes`) times the water's beam attenuation over 2 per metre,
so a brown lake or an algal pond is thick with them and a pool has next to none. THE WET LENS
(`render/wet_lens.hpp`): leaving the water, a sheet covers the lens and its top edge runs down the
screen over half a second, accelerating, the view under it rippled; it leaves 40 drops as it
passes, more small than big; a drop over 0.02 screen heights slides, faster the bigger, and leaves
beads behind it; every drop dries over its life (5 s for the biggest), and a splash near a dry
lens spatters it. The drops are the CPU's (`step_wet_lens`, off its own `core::Rng`), so a lab
digests them and a replay shows the same ones. The pass (`water.lens`) runs after TAA-U at the
output's size, each drop a lens of water showing the scene behind it upside down and out of focus
with a dark rim and a highlight; post reads its target only while the lens is wet.

**Built (M24h3, part: the surface from below).** The surface an eye under the water looks up at is
drawn as geometry: the `water.below` pass draws the body's own rings and waves (the same vertex
stage, the same slopes as from above, so the window's edge breaks up with the real waves) into two
targets, tested against the opaque depth (a ceiling over a flooded passage hides the surface past
it). What stands no higher than the level at rest hides it too, whatever the waves do there: a
walkway or a ceiling flush with the water would otherwise show torn patches of the surface in the
troughs. Each pixel's ray is refracted out by Snell's law (n = 1.333) and the two shares are the exact
Fresnel terms for light leaving water, averaged over both polarisations, so the window's rim
brightens toward total internal reflection and none is drawn as a mask. Out through the window the
world above is read along the BENT ray: from the game's view up when it hands one in
(`WaterViews`, below), marched along the ray from where it leaves the water against the view up's
own depth (`up_depth`, reversed: `kWaterUpNear` over the height above the level) until it meets
what the view up drew, so what stands over the pool is read where it really is and grows nearer as
the eye rises (a fixed read 6 m along the ray, the first version, gave the same picture at every
depth: only the window's size changed), else marched in screen space through the depth copy, else the sky's model
over the room; so the whole hemisphere is squeezed into the 97-degree cone, the room's walls round
its rim, from any depth. Past the window the surface mirrors the water below: the game's planar
mirror under the surface, else marched; what the reflection finds is fogged over its own way
through the water, and the share that finds nothing goes out beside it for `water.under` to fill
with its veil looking down. `water.under` lays the underside in where the eye's ray meets it before
the scene, fogged over the way there; the eye's own three fixed ripples and its flat-window test
are gone. A look with `window` 0 (the classic tint) sees through the surface as through air.

**The window shut** (`WaterQuality::window` off, a competition's rules): nothing over the water is
read from under it, no view up, march or sky, so nobody there shows, not as a shade either. The sheet
mirrors the water below at every angle, unbroken (its fog on the mirrored way thinned, or the mirror
would be one flat colour), and the light over it lies on its waves (`water_surface.wgsl`'s
`shut_light`): the light of the room as it falls on each spot of the body's grid
(`render/pool_light.hpp`, its contrast against the grid's mean opened up), so the surface is bright
under a window or a lamp and dim under a bridge. The waves are shaded smoothly, never gathered into
the light's net: a net there read as a texture painted on the water. A floorless pool's top seen
through its underside closes the same way. A game draws no view up then (`wants_view_up`); under
rules where a shot over the water may not show, it also hands `light_pool` no guests (rockets,
blasts), and its mirror draws the map alone.

**Built (the rim, and flooded passages).** The Fresnel terms are taken per colour (n = 1.331,
1.334 and 1.339 for red, green and blue: blue's window is the narrowest, so the rim is fringed) and
averaged over the normals the pixel cannot resolve (half the slope variance its waves lose to the
footprint tilts the normal in the plane of incidence; three Gauss-Hermite nodes), so a far or
choppy rim fades into the mirror over a few degrees, as on real water, while a near calm one stays
sharp; the waves a pixel does resolve break it up. The light through the window is n^2 (1.78)
times the air's radiance, the whole hemisphere gathered into its cone, and `water.under` blurs the
underside with the eye's own blur by its distance, from the taps that hold the surface. Every body
the eye is under whose water reaches down to it is drawn from below (`Water::Slot::under`), the
depth test keeping the nearest, so a flooded passage between two pools sees the far pool's surface
rather than through it; with the eye under, a pixel no underside covers is never the flat level
(that fallback is the waterline's, with the eye over the surface). The surface over a point
(`level_over`, up to four tops) is the level of the top whose box holds it, else the tops' levels
weighed by the inverse square of the plan's distance to each box: the eye's depth, each point's and
the shafts' read it, so down the passage the light changes smoothly from one end's to the other's.
Judged in a classic map's flooded passage (dm3's, under the pent pool and 3 and 5 m under its big
pool) through `se-client`, before and after (private pictures).

**One water of many bodies.** A map's water is seldom one box: a flooded tunnel opens into a pool a
step higher, a pool is cut into rectangles round its pillars, two pools are seen through one door. An
eye that moves through them must see one water, so nothing the look depends on belongs to the body the
eye happens to be in. The fog, the veil and the room's light in the water are those of every body the
eye is under, weighed by 1 / (d^2 + 1) of the plan's distance to each (`under_waters`); the game's
pictures go to the levels that show on the screen (`render/water_views.hpp`, below); and the net of
light on what stands in the water is the nearest open surface's, dimmed out and in when another's
takes over (`net_body`). When any of these hung on the nearest body, dm3's tunnel flipped from bright
green to dark blue between two steps, its pool's surface from flat to a mirror with it. A
body beside the eye counts from nothing at its level to whole as far under it as the eye is beside it,
so a shaft that falls from a high pool past a low one's surface (e1m4) takes the low water in softly.
An eye in water that no body stands for (a map may flood a place with no surface over it) is handed in as
`kEyeInWater`: it is in the nearest body whose water reaches as deep, never in the air.

Under a lit room (the "pool" look: `ambient`) the water's light is that of the surfaces round
the eye, in a third of the water's hue, and the eye adapts to it (at most three times, and no more
than the depth's dimming gives back), so the window is a few times brighter than the water rather
than a lamp in a black sea. Lifted to the target alone, a dim hall's pool came out two to three
times brighter than the hall over it (Niclas, 2026-12-10, dm3's big pool: mean luma 46 level and
61 looking up under it against 25 over it; after: 20 and 31). Seen from below,
the surface's coarse rings lift the vertices a finer ring covers (from above they sink): sunk, they
hung between the eye and the bed and hid it.

**In a room, the room's light.** Three things in a pool take light a hall does not have unless they
are told. FOAM (`shade_water_lit`) takes the sky's by the share of the day the water gets, then the
room's own: with the whole sky's, white water indoors glowed blue. A splash's DROPS know no pool:
the game that throws them lights them by the room at their place. And
the FOG over a mirrored wall: a game draws the mirror and the view up with one flat colour of fog where
the room itself is drawn with the living fog, so both are read through `relit_fog`
(`wgsl/water_surface.wgsl`), which takes the flat colour out by its own law and lays the living fog's in
its place; without it a map's blue fog stands along every water's edge.

**The sky through the window** is the sky's own picture, clouds and all, wherever the view up shows a sky
face (its alpha 0), however roofed the pool: an opening in a hall's roof is no lamp. The
fog on what the view shows is by how far that stands, never by how far the bent ray went.

**Built (M41s, the underside from the air under it; `render/water_underside.wgsl`).** A body whose
water hangs over open air (`WaterDraw::open_below`: a classic map's pool with no bed, which a player
drops through to the room under it; `bsp::app::pool_site` finds air where its liquid ends) shows
an eye in the air under its floor its underside: the shared geometry at the floor (`sun.z`) under the
top's own waves, laid past the top's box (a pool's bottom may be wider than its top) and kept where
the opaque map does not stand at or in front of the floor's plane (the ceiling round the hole is
flush with the water's bottom, so it is drawn with no depth test and the undisturbed plane's
distance is weighed against the scene's; with no depth test, the coarser rings' fragments under a
finer ring's footprint, lifted out of the way for the top's depth test, are dropped, or they show
through walls the plane test passes). It is lit as the top is, turned over: the air's Fresnel
mirrors what lies under it (the game's planar mirror in the floor's plane, else marched), and the
rest is the view up through the water: the ray bent in by Snell's law, carried to the top, bent out
through the top's waves there, the world over the pool read along it (the view up from the top),
dimmed by exp(-c L) and filled with the water's own light. Light that came in through the bottom
always leaves a level top, so there is no window's rim to see through a flat slab; where the top's
waves tilt it past the critical angle, the top mirrors the water's inside back down. Judged on the
start map's drop to its fourth episode through `se-client`, before and after.

A coarser level's triangles round the finer one's rim tilt up off the floor, so a fragment is also held
against what stands before it by its own distance less `kLifted`: with the plane's alone a sliver of a
far pool showed on the walls before it.

**Built (M41t, the underside drawn as water; `render/water_underside.wgsl`).** Played, the physical
underside read as a brown pane of glass: a hall's pool lies nearly still, the air's Fresnel off its
bottom is a few per cent, and through a flat slab the room over it just shows, dimmed. So the
underside now draws two surfaces a player knows, each as it looks in a pool the right way up. THE
BOTTOM, as water seen from over it (its "over" the hall): its slopes shown `kShowWaves` (4) times
steeper (the look only; the geometry and what floats keep the true waves), the hall mirrored by the
Fresnel reflectance off water but never under `kSheen` (0.3, a pool seen from its side at a low
angle), the hall's lamps glinting on it, and what is seen into it bent by its waves. THE TOP, as
water seen from under it: the eye's ray goes on into the water at its OWN angle (as if the eye were
in the water), bent only by the bottom's waves (`kBend` times their refraction), to the top, where
Snell's law takes it out within the 48.6 degree window through the top's waves (the view up, else
the screen where the view up does not reach: never smeared from the view's edge) and the exact
Fresnel terms for light leaving water mirror the inside past it (marched from the top along the
mirrored ray, else the water's own light). The window's light is n^2 the air's and flickers with
the top's caustics. The room over the pool is warped twice, once by each surface. The cost: only the
underside's pixels pay; one caustic sum, the lamps' loop over the pixel's cluster, a three-tap
Fresnel and a screen-space march only where the top reflects totally or the view up misses, the
same class of work as the surface seen from below (`water.below`), which marches every pixel.

**Built (M24h3, the caustics and the shafts; `render/wgsl/water_body.wgsl`).** THE CAUSTICS are the
light the living sheet throws (`net_under`, § The living sheet): bright threads where the crests
focus the sun, dimmer cells between; a still surface throws none. Only the sun's share
of a face's light is moved about (a level face's under the open sky), times the share of the
surface the sun reaches (`WaterDraw::sunlit`; a classic map's found by rays to the sun through its
leaves, again as the sun moves). They lie on what stands under the surface seen from below (a wall
at its slant to the sun) and on the bed seen through the surface from above. THE SHAFTS: the eye's
ray under the water is marched in sixteen steps out to 24 m (offset per pixel and frame for the
resolve), each step lit by one slice of the same net carried down the light's way (`net_shaft`, so a
shaft is one thread of it all the way down), dimmed per band over the way down and the way back, times Henyey-Greenstein's
forward scattering (g 0.8, capped at the peak), in the hue of what the water SCATTERS
(`Optics::shaft`; never of its whole attenuation, which in clear water is mostly the red it
swallows, and drew orange shafts under a white moon): shafts fanning down toward the sun's side and
swaying with the waves, darker water between (never by more than a third). The `gpu-underwater`
lab shows each off beside on (`caustics`, `shafts`) and fails when either adds no contrast; the
window is measured as the radius where the mean luma round a ring crosses halfway (the waves break
its rim into fragments). `UnderwaterLook::caustics` and `shafts` scale them (1 in every look but the
classic tint).

**Built (M24h3, part: a game's own views; `WaterViews`, `set_water_views`).** A game that can draw
its world again hands the water two pictures for one body. THE PLANAR MIRROR: the world drawn with
the frame's camera turned over about the body's level (its view_proj times a flip of the height,
its eye mirrored), with its depth, alpha 0 where it shows the sky; from above, each pixel's
reflected ray is read where its mirror image lands (the reflected leg's length off the mirror's
depth), the sky's model only where the mirror shows a sky face, the room where the image falls off
the picture, and the sun glitters only where the mirror shows the sky. With the eye under the level
it is the mirror of the water below, for the total internal reflection. THE VIEW UP: the world over
the level drawn from the surface straight over the eye looking up across 150 degrees, read along
each refracted ray; a ray bent out nearer level than 72 degrees is read at that rim along its
bearing. A classic map's are `kits/bsp/app/bsp_views.hpp` (§ A classic map's pools).

**Built (M128: whose water has them; `render/water_views.hpp`, `pick_water_views`).** Each set of
pictures is a pass over the world, so the engine says whose are worth it, each frame:

- **Levels, not boxes.** Bodies at one level are one plane, so one mirror serves them all, from over and
  from under; the view up serves those that lie within 4 m of one another (`kWaterJoin`).
- **By what shows.** A level counts by the share of the screen its tops cover, and only while its
  surface really shows: the draws of each body run under an occlusion query, answered two or three
  frames late. The rock over a flooded tunnel is a top like any other to its box and never shows a
  pixel, so it takes no picture from the pool ahead.
- **Two at once**, the second from 1.2 % of the screen; with no surface showing none is drawn. A level
  with its picture gives it up only to one half as large again.
- **Never a jump.** A surface that has stood on the screen without its picture has it faded in over
  0.3 s and out again, the screen's march for the rest; one that enters the view has it whole.

**Built (the gusts, the stir and the day on the water; `WaterDraw::gusts`, `stir`, `daylight`).**
The wind never blows evenly: with `gusts` on, the short waves (the detail band and its tail's
roughness) are raised and laid by a field of value noise in the plan and in time, two sizes (a puff
some metres across in lulls a few times wider), drifting downwind at most of the peak's phase
speed, from near calm in a lull to nearly twice the mean under a puff, so ripples come in patches
and no stretch repeats. Water no wind reaches is never glass: `stir` is a faint slope off a noise
that wanders in time (two sizes, 0.9 and 0.3 m), a far pixel taking it as roughness. Water in use is
never still either: `chop` is the rms slope of what swimmers, a diver's splash and the walls turning
their rings back leave on a pool, short waves running every way at once with no wind at all, laid
in the living sheet with the sea. A wild lake takes none; Shooter's Edge's pools 0.05. `daylight` is
the share of the sun's and the sky's light on the water itself, apart from the share of the sky it
mirrors (`open_sky`): a courtyard's pool sees the sky overhead, but its walls keep most of the day
off it.

## Light through the surface (`engine/render/wgsl/through_water.wgsl`)

A lamp on one side of a pool's level lights a point on the other side along a BENT path: straight
to the surface point where Snell's law holds (n_air sin a = n_water sin w, n = 1.333; Fermat's
least time, found by halving along the plan), then straight on at the other angle. A renderer
hands its frame's pools in (a box on the plan, a level, the light's extinction in the water, the
ripples' rms slope; eight at most) and asks `through_pool` for a lamp and a receiver; the answer
is where the path crosses and the share of the light that gets through:

- **The shadows follow the bent path.** A shadow map is drawn along straight lines from the lamp,
  so the two halves are tested apart: the lamp's half at the crossing, the far half marched at a
  few points, each a hit where the casters' cube saw something just short of it along its own
  line from the lamp. A swimmer's shadow on a pool's floor falls where the bent rays put it, and a
  body over a lamp on the floor throws a wider shadow onto the ceiling (the lamp seems 1/n as deep
  from the air). Capsule shadows test the two halves the same way.
- **Ripples.** Three crossing travelling waves at the body's slope tilt the far half (into the
  water a ray turns by 1 − 1/n of the tilt, out of it by n − 1), so a shadow's edge wobbles more
  the deeper it lies; coming out of the water their curvature focuses the lamp's light into a
  moving web on the ceiling (going in, the water's own pass lays the bed's caustics).
- **The share.** Fresnel's transmission at the angle in air; the surface's lens: the light falls
  off with the way it seems to come (in air + in water / n going in, n times that coming out)
  rather than the straight line; the water's extinction over its way through it.

The walls' own shadow cube stays straight (the pool's walls hide the same either way). The Quake
games fill the pools from their drawn water bodies in the lit looks (`world_extras.cpp`'s
`dress_extras`); a game that hands none gets straight paths, as before. Picture: `se-deaths
--victim-at=1088,290,200` on e1m2, a knight over the pool's lamp at 1088,312,129.

**Figures lit across the surface** (`engine/water/through.hpp`, the same crossing on the CPU, still
surface): a figure is lit on the CPU, so `light_across` hands its moving lights the bent direction
and the share through the pools, and the Quake games' figure light (`world_models.cpp`) then asks
whether another figure stands in the way, along each half of the bent path, as an upright capsule
with a soft edge. The map's lamps that throw figure shadows (dynamic ones and, under
`r_fill_shadows 1`, the plain ones) darken the floor light a figure takes by the share the others
hide. `r_figure_shadows 0` switches figures shadowing figures off; the classic look never has it.

## A classic map's pools (`kits/bsp/app/bsp_liquids.hpp`, `bsp_views.hpp`)

A classic map's water lies level in rooms, so its pools are drawn as rooms make them:

- **Where a pool lies** (`kits/bsp/app/pool_cut.hpp`): the water is drawn by boxes on the plan, and
  a pool's box can take in a dry corridor or a floor lower than its level. Such a pool is cut into
  rectangles, one body each, that keep clear of every dry place; slime and lava the same.
- **The site** (`pool_site`, once a map): the depth is the map's own liquid leaves marched down from
  the top (a pool's volume reaches the deepest of it, so an eye at the bottom of a 5 m pool is in
  it); rays from over the pool, sixteen ways at four heights and straight up, marched through the
  leaves to the sky or a wall, give the share of the dome that is sky and the share of the low rays
  toward the wind that reach it (a window or a doorway it blows in by). The pool's share of the open
  map's wind is 0.8 of the second plus a quarter of the square of the first, so a closed hall's pool
  gets none of it (only the stir and the game's chop move it), a courtyard's a little, a pool under
  a window facing the wind most of it.
- **The wind** is the weather's (`sv_wind`, `sv_wind_dir`; `r_wind 0` still air) times each pool's
  share, laid by `water::lay_waves`'s own-wind form, and laid again when the cvars change.
- **The room's light** (`light_rooms`) is what the lightmaps say the pool's bed is lit by (the
  light probe), floored like the walls; the water's colour is that light in it, the day only by
  the dome's share. Under the living light a body may have a grid of the lamps' light instead
  (`set_water_light`; [rendering.md](rendering.md) § The living light): coloured, and as bright at
  each spot as the lamps that reach it.
- **Visibility into the water**: a classic map's visibility was often worked out with the water
  opaque, so from the air a see-through pool's walls and floor are not in the eye's set. The cull
  reads `see_into_water` (bsp/map.hpp) instead while the modern water is drawn: whoever sees the
  air over a pool sees on into the water under it. With the eye in the water, or within its
  waterline band over the level, visibility is off.
- **The eye in the water** is the map's word: its leaf at the eye (`eye_water_body`), at any depth
  and in a flooded passage beyond the top's box, handed to `prepare_water`.
- **The mirror and the view up** (`bsp_views.hpp`, "bsp.views"): the map drawn again at half the
  render's size for the nearest pool (in the water, the nearest surface over the eye, its top's box
  at its level: in a flooded passage the pool swum toward once it is the nearer; else the nearest
  the eye stands over), every face, those on the water's far side dropped by the frame's sixth
  plane (zero in the frame's own view), the sky faces left at alpha 0. The view up stands on the
  top's box at the point nearest the eye, a quarter metre inside it (`up_place`): from a flooded
  passage, the point straight over the eye is rock.

**Under water**, the plan: one `UnderwaterLook`, derived from the body's optics and open to
every knob a game wants:

| Knob | What it does |
| --- | --- |
| Absorption and scattering | The fog: the scene fading into the water's own colour with distance, red first; the visibility in metres |
| Blur | The eye in water loses most of its focusing power, so the bare-eyed view is blurred by distance; a mask or goggles sharpen it (and magnify by about a third) |
| Distortion | A slow refraction wobble |
| Light shafts | The sun's rays through the surface, masked by the caustics |
| Caustics | On everything under the surface |
| Snell's window | Looking up, the sky only within about 48.6° of straight up; beyond it, the surface mirrors the water below |
| The waterline | A camera half in: the image split along the surface's line with a meniscus; drops on the lens on leaving the water |
| Particles | Suspended matter drifting by, thick in murky water |
| Tint and warp overrides | A stylised look (the classic first-person game's flat tint and screen warp) |

Presets: `"eyes-open"`, `"mask"`, `"murky"`, `"classic"`.

**The quality ladder** (M8f4): the FFT's size and cascades, the reflections (SSR or the probe
alone), the caustics, the ripple field, the foam's history each have stops and prices like
every other picture row.

## Level of detail: simulate and draw only what is close enough to matter

Water a player cannot reach and cannot see the waves of costs nothing to simulate, and the
water at his feet is where the picture is judged. So both halves run in tiers by distance, and
the one rule that keeps the game deterministic decides **what the distance is measured from**:

- **The simulation's tiers are measured from the game's own state**, never from the camera: from
  every **actor** the game names (each player, each floating body that is moving, each swimmer,
  a breach that has just opened). A camera is a machine's and differs between a server, its
  clients and a replay; a player's position is the same on all of them. In a single-player game
  the two are a few metres apart, so nothing is lost.
- **The picture's tiers are measured from the camera**, and nothing the picture does is read
  back by the simulation.

| Tier | Simulation (from the nearest actor) | Picture (from the camera) |
| --- | --- | --- |
| **Near** (about 0–60 m) | Every wave component and every wake; a flow region at its full cell, every step; floats and swimmers on all their probes | The finest rings; the simulation's components, all three FFT cascades and the ripple field as geometry and normals; caustics, foam with history, splashes and spray, refraction, SSR |
| **Mid** (about 60–400 m) | The waves are a pure function, so they are only ever evaluated where asked and cost nothing here; wakes past their decay radius dropped; a flow region's cells merged 2×2 (and 4×4 farther) and stepped at half the rate; a float with no actor near **sleeps** at its rest pose on the analytic surface | Coarser rings; the FFT cascades fading out one by one as their wavelength drops under a pixel, their slopes folded into the specular's roughness; Jacobian foam; no ripples, no caustics, no particles |
| **Far** (beyond about 400 m) | A settled flow region **sleeps** (its state held, costing nothing until an actor or a breach wakes it); a channel's steady profile stands in for a far stretch of simulated river; nothing else | Only the long components as geometry; every shorter wave folded into the lighting (the filtered slope variance), so the far water glints right and never shimmers; the sky's reflection, no SSR |
| **Horizon** | Nothing | The sea drawn analytically to the horizon in the sky pass's terms, matching the far rings' colour at their rim |

**Changing tier never pops and never loses water.** A flow region coarsened merges each 2×2
block of cells by summing its quanta and averaging its bed and momentum; each coarse face keeps
the crest of the finer faces along it, so a wall thinner than a coarse cell still holds its
water. Refined, each coarse cell's water is levelled over its four finer beds (lowest first)
to the quantum. The finest bed is always kept, so at a coarse tier `flow_at` stands the coarse
surface over the true bed (a rock inside a coarse cell stays dry). Measured in `water-lod`, a
flood changed tier six times in 12 s holds its water to the quantum, and the surface moves by
a median of 1–3 cm (95th percentile 2–16 cm); the largest jumps, up to 2.5 m, are on the cells
beside a 6 m wall, the relief a coarse cell cannot see. `tier_for(flow, actors, near, mid,
band)` picks a region's tier from the nearest actor, moving each edge out by `band` while the
region is inside it (hysteresis), so an actor wobbling on a boundary does not flicker it. A sleeping float wakes exactly on
the analytic surface it slept on. On the picture's side each cascade and each effect is faded
by distance over its band rather than switched, and the `water-lod` lab's per-distance-band
picture diff holds it.

**The tiers' distances are a game's to set** (a shooter's room is all near, a mountain's
valley lake is mostly far, a watercraft racer's sea stretches to the horizon) and the quality
ladder scales the picture's: a phone's near tier is shorter than a desktop's.

## Sound (`engine/water/sound`, M24j)

Voices built on the synth, driven by the water's own numbers: lapping (noise bands by the
spectrum's height and period, louder at a shore), a river's rush (by discharge and speed), a
waterfall's roar (by the drop and the discharge, low and wide), splashes by the event's speed
and size, a swimmer's strokes and breaths, and the world muffled under water (a low-pass and
a damped room) with bubbles.

**Built** (`engine/water/sound.hpp`, on the synth in `engine/audio`). **What is heard** is one
function, `hear`: it asks `sample` at the ear and on seven rings round it (1.5 to 96 m, each
twice the last, eight directions), so the sound can never disagree with the physics or the
picture about where the water is, and adds the flow regions' sheets. Each voice is an
INTENSITY at the ear, the power the water spends where it is over the square of the distance:

- **the lapping**: the waves' energy, rho g (the whole sea's variance Hs^2 / 16 from
  `Sample::hs`, the laid crests rising over it as they pass), spent in full where the water is
  shallower than 1.2 m or the next ring out is dry (the shore) and at a twelfth on open water;
  its **surf** is the breaking share of it (`Sample::breaking`);
- **a river's rush**: the bed's friction, rho c_f |v|^3 with c_f = 0.004, over a channel's or a
  flow region's wet points, so a mountain stream is far louder than a slow deep river of the
  same discharge, as it is;
- **a waterfall's roar**: each sheet's fall, rho g Q h, at the distance to where it lands, over
  2 pi r^2: twice as far is half as loud (the `water-audition` lab's chart).

A ring's points each carry the share of an even sheet of water their sector has, the same on
every ring, because the area grows as r^2 as the intensity falls as 1 / r^2. A level is the root
of the intensity over its voice's full one (`kFull*`), held at 1.5. Each voice also carries
where it comes from (the pan, by the ear's heading) and its intensity-weighted distance, with
which the air takes the highs.

**The water bed** is seven noise layers on a rack, a pure function of the hearing
(`water_targets`): the lap (pink, a band falling with the waves' period), the surf (a high
pink band), the rush (pink, brighter with the current) and its babble (a narrow white band),
the roar (brown, darker the bigger the drop), the spray (the drops landing round the ear: only
near the foot) and the room under water. **Under water** (the ear more than 0.4 m down) the
water's own voices keep their level and lose their highs to 500 Hz, and the room (a low brown
hum, louder near a fall) comes up; `muffle` pulls a game's AIRBORNE layer or one-shot down to
420 Hz and a quarter of its level, so the whole world goes under together.

**Bubbles** ring at their Minnaert frequency, f r = 3.26 m/s at the surface's pressure (a 3 mm
bubble at 1.09 kHz), a sine rising a little as it nears the surface. They are a river's babble
(1.5 to 5 mm, above water), the churn under a fall and round a swimmer under water (2 to 12 mm),
and the cloud a splash takes down. **Splashes** (`play_splash` off a `Splash`): the crack and
the drops falling back, pitched down and stretched as the body grows, and the cavity's whump
(`plunge`) growing faster than the crack, so a pebble plips and a boulder booms. **A swimmer**
(`play_swim` off `SwimEvents`): the splash in and out, a stroke (the pull, the drops off the
arm, the hand going in), a breath every other stroke with his eyes out, a few bubbles from a
stroke under, and the gasp coming up.

Not yet: a fall heard through the rock between (the rings know water, not ground); the room's
own echo under water (the synth's echo is one room for every voice).

## Rain on the water (`engine/water/rain`, `render/water.wgsl`, M36d)

**The drops** are the rain's own spectrum (`wind::drops_per_m2s`, `docs/rendering.md` §
Precipitation): the exponential count N0 e^(-L D) (N0 = 8000 / m^3 / mm, L = 4.1 R^-0.21 / mm)
carried down at each size's terminal speed. About 1300 drops land on a square metre a second at
1 mm/h, 150 of them a millimetre or more; of 2 mm and more, 19 at 2.5 mm/h and 430 at 25 mm/h,
their mean size 2 + 1 / L mm (`mean_drop_over`: the spectrum has no memory).

**The rings** (`rain_rings` in `water.wgsl`): the frame carries the drops of 2 mm and more and
their mean size (`Weather::rain`, mm/h of liquid, packed into `frame.mist.zw`); a smaller drop's
ring is a few centimetres and gone in a blink, too small to draw. A body takes them under its
open sky (`WaterDraw::open_sky`, so a cave's pool under its roof stays still). Each drop sets
off a ring whose front runs out at 0.25 m/s, about the slowest a ripple runs, and dies in 0.9 s,
its crests lengthening from 3 to 13 cm as the longer waves run ahead; its steepest slope is 0.4
for a 2 mm drop, falling with the square of its age. The drops are dealt to cells 0.6 m across
in ten offset layers, each cell at most one ring alive, the share of cells holding one
1 - e^(-drops / held), so a drizzle's rings are scattered and past the 30 or so a square metre a
second the cells can hold the near water is crowded with them. A ring's crests too short for
the pixel go to the glitter's roughness as a wave's do (their expected variance, so far water
dulls evenly and never sparkles), and what the cells cannot hold roughens the water at every
distance: a lake far off in a downpour is a dull, even grey. Past twice a pixel the longest
crest, a pixel only takes the roughness, so the rings cost nothing far off. Fall Line's frame
hands its eye's rain to the frame, so an outdoor liquid rings and an indoor one does not.

**The sound** (`hear_rain`, the rain bed, `rain_drops`): the rain's loudness is the power its
drops bring down, their kinetic energy a square metre a second, 1/2 rho R v^2 with v the median
drop's terminal speed (`rain_power`), and every voice's level is the root of that over a
downpour's (50 mm/h), held at 1.5: a drizzle is 30 dB under a downpour, a cloudburst past full.
Where the ear is (`RainPlace`: the open sky over it, the water round it, a roof over it) splits it:

- **the patter**, the drops on the ground round the ear where the fall reaches (pink, a band
  rising with the drop's size);
- **on water**, each drop that goes in traps a bubble that rings at its Minnaert pitch: a light
  rain's drops of about a millimetre trap ones of about 0.23 mm that ring near 14 kHz, so a
  lake in the rain hisses high, and a heavy rain's bigger drops ring lower (a white band from
  14 kHz falling as the median drop passes a millimetre);
- **the drum**, the drops on a roof over the ear (a pink band near 600 Hz);
- **the wash**, the rain over the land round the ear out of sight, heard under a roof too;
- **driven snow**: snow is near silent as it falls; driven on a wind it hisses past the ear,
  by its rate (full at 5 mm/h of water) and the wind (from 5 m/s, full at 20).

In a light rain the drops nearest the ear (within a tenth of a square metre: a hood, a puddle at
the feet) are heard one by one, a tick on the ground or a plink on water (a bubble, `bubble`),
up to three a frame and fading as they thicken; past 60 a second they are the patter alone.
The `rain-audition` lab renders eight places (a drizzle, a light rain and a downpour in the open,
the light rain and the downpour by a lake, the downpour under a roof, a blizzard and the same
snow in still air) and the levels against the rate.

## Adding water is one call (M24k)

Built. A body is one call, the step is one call and every question is one call:

```cpp
water::World world(wind_field);                               // the air the waves grow from
water::add_lake(world, shore_outline, /*level*/ 412.0, {.look = "nordic-clear"}, bed);
water::add_river(world, centreline, /*discharge m³/s*/ 6.0, {.look = "glacial"});
// each step:   water::step(world, dt);            (the flow regions; a lake costs nothing)
// any query:   water::sample(world, x, y, z, t);
// each frame:  the renderer and the sound (water_bed_update) read the same world
```

`water::step` steps everything in the world that is stepped, which today is the flow regions
(the lakes, oceans, channels and volumes are pure functions of the time, and the wakes prune
themselves as they are emitted); a game's floating bodies and swimmers stay its own.

**In a game repo, `ge add water [<name>]`** (default `water`) writes it from
`templates/water/` and links `ge::water` into the game's simulation:

| File | What |
| --- | --- |
| `sim/<name>.hpp`, `.cpp` | `make_<name>(wind)`: a lake about 85 m by 55 m on a 12-point shore, its bed a bowl 6 m deep shelving to 0.3 m at the shore, the look `nordic-clear`, the wind from +z; its waves laid down to 0.25 m (`World::lay.shortest`), since a small lake's sea is shorter than the default's 1.5 m and would otherwise lay no component at all |
| `labs/<name>_lab.cpp` | A picture lab, three shots: the lake from above, every pixel one `sample` (the look's water-leaving colour over the bed at that depth, white where the waves break); 6 m by 8 m of the windward and of the lee water side by side at 25 px a metre, shaded by the waves' normal; and a section across it (the surface over the bed, the waves drawn forty times over). The numbers: the sea's height at the lee and the windward water, the depth, the look's visibility |
| `tests/sim_<name>_test.cpp` | Wet and deep in the middle and dry past the shore, a sample's bits replayed, the lee shore rougher than the windward one |

It syncs the `water` consumer skill (`plugin: water`: a repo gets it once it links
`ge::water`), which tells a downstream agent how to lay each kind, choose a look, float a hull,
pick a swimmer, break a wall into a flow region and hear it. The scaffold's lab draws on the CPU
raster: the engine's GPU layer is not published to game repos yet, so the drawn water a game
gets is the engine's own `gpu-water` once it is. Packaging's `scaffold` job grows a repo with
`ge add water` and holds it to `ge check`, its tests and its lab's smoke pass.

Not yet: waking a lake or a volume into a flow region when the game breaks what held it (a game
lays the region with `add_flow` and `fill_to` today); a window of the GPU's water in a game repo.

## Fall Line's tarn (`games/fall_line/kits/mountain/tarn`, M24l)

The generator lays no water, so no dealt map moves; a game lays it after, as a `MapLake` in
`Level::lakes` (`mountain/mapgen/types.hpp`). Fall Line's free ride lays one tarn
(`sim/free.hpp`'s `free_map`):

- **The site** (`find_tarn`): the flattest open ground 60 m round between 0.45 and 0.85 of the way
  from the mountain's base to its summit, where a glacier's cirque leaves its basin, the whole
  reach the tarn reshapes (twice its shore out) 30 m clear of every run, ski route and lift line.
- **The shore** (`reach_of`, `shore_of`): the radius swelled and pinched by two lobes and three
  (12 % and 7 % of it), turned by phases off the site. The surface is the shore's lowest ground,
  so on a slope the ground above is cut back into a headwall.
- **The ice** (`tarn_ice`): `air::lake_ice` at the surface over the winter so far (`winter_days`:
  since the freeze-up, mid-November in the north and mid-May in the south, none in the summer
  half). Ice that bears a skier (90 kg by Gold's formula, about 5 cm) is filled flat at the
  surface: to a skier a frozen tarn is a level field of snow, and only the wind's swept patches
  of bare ice are drawn on it. Thinner ice, or none, lies over a bowl dug 6 m under the rim and
  drawn as the water (`add_lake`, the dug ground its bed) or as young black ice over it
  (`freeze_water`).
- **Onto open water** (`sim/lake.hpp`, M24l3): a skier whose skis reach the surface inside an
  open tarn's shore either skims it or goes in. Faster than 13 m/s and on his feet he SKIMS (a
  `skim` event): his skis plane on the surface, held on it, turned by his steer and slowed by
  the water's drag (0.012 per metre times the speed squared, so from 15 m/s he goes in about
  50 m on); he reaches the far bank on his skis, or drops under 8 m/s and goes in. Slower, or
  down, he goes IN (a `sank` event, `value` the ice that broke).
- **In the water**: the engine's swimmer in the body regime (§ Swimming), dressed as a skier
  (`skier/swim.hpp`'s `dressed_skier`), in water at `tarn::kTarnWater` (4 degrees). He floats on
  his jacket's air, takes the cold shock and swims flat out for the shore straight out from the tarn's middle, his feet never
  under the dug bed; at the shore, or where the water is under 0.9 m deep, he climbs out (an
  `ashore` event, `value` his seconds in the water) and is stood on the bank facing away from
  the water. Drowning, at swim failure or after 90 s he is reset as if he had asked. The
  swimmer's state is the racer's, so a run in the water replays.
- **The snowmobile on it** (`sim/lake.hpp`'s `sled_on_lake`, M24l4): the free ride's machine,
  ridden, its belt down at the surface inside an open tarn's shore. Faster than 11 m/s across
  the water it PLANES (a `skim` event): held level on the surface with its belt 0.15 m under,
  its paddles driving it on (3.9 m/s² at full throttle against 0.012 per metre times the speed
  squared, so flat out it holds 18 m/s), the brake digging in (2.5 m/s²) and the bars turning it
  (0.5 rad/s); over the far shore it is on the snow again with him still on. Slower than 6 m/s,
  or onto the water slower than it planes, it GOES UNDER (a `sled` event, `sunk`): the machine
  sinks to the dug bed, its engine drowned, and its rider is thrown into the water with the way
  it had and swims out as above. The press cannot take a machine under the water; his reset
  hauls it out onto the bank nearest it, stood on its belt, and puts him back on its boards. A
  rider who hops off a planing machine goes in, and it goes under where it is.
- **Heard**: going in and climbing out are each the water's splash (`play_splash`, the body's
  size and speed) on the effects bus; through ice, the sheet cracks first (the bank's
  `ice_crack`: a white crack, then the falling whistle a thin sheet carries off across the
  lake, twice, over the slab's knock). The bot's free-ride lines keep off the open tarn (no run
  passes within the 30 m it is kept clear).
- **The sheet as drawn** (`mountain/app/ice_look.hpp`): clipped to the shore, every corner of
  its grid outside drawn in to the nearest point of the shore, so its edge is the lobed shore's
  own line and never a stair of cells.
- **The thaw** (`tarn::thaw_of`): over the winter's last 40 days the ice grown by then melts away
  to nothing and goes ROTTEN, its strength falling to half of sound ice's (`bears(lake)` takes
  it as thinner sound ice, Gold's load going as the thickness squared), so spring ice that is
  thick enough by the tape may not bear. Drawn, the snow on it goes to grey wet slush and the
  swept glass to dark rotten ice, both wet; where it no longer bears (over the dug bowl) it
  stands off the shore over a MOAT of open water up to 6 m wide (`moat_of`), the shore melting
  first. `MapLake::thaw` carries it.

## A real face's lakes (`games/fall_line/kits/mountain/tarn/mapped.hpp`, M24l2)

A real face's standing water comes off the open map data with its hints (`real_hints.hpp`'s
`HintLake`, baked by `make lab LAB=real-hints ARGS="--bake --fetch --water --write"`): every
lake, reservoir and pond the map draws (a river's or a canal's area is flowing water and is not
one), each its outer shore, clipped to the face's square, thinned to 4 m and kept from 2500 m²,
the largest 24 a face. They ride after the woods in a face's packed hints, so the lifts, pistes
and woods baked before are kept bit for bit. The generator builds no water and reads none of
it: a game lays them after it, as the free ride lays its tarn.

- **The lake** (`mapped_lakes`): the shore as mapped (`MapLake::shore`; `shore_of`, `on_lake`
  and `reach_of` read it in place of the tarn's lobes), its middle the centroid, its `radius` the
  circle's of its area. The elevation model reads a lake flat, but the generator lays its own
  mountain over the face, and the ground it leaves inside a shore can rise 25 m across it; the
  surface is set at the ground's lowest 30 % there and the rest cut down to it.
- **The ice**: the tarn's (`tarn_ice`, `thaw_of`) at the lake's own height, so a valley lake
  opens while a high one still bears. Ice that bears fills the shore flat at the surface; open
  water lies over a bowl a tenth of the lake's radius deep (2 to 12 m), shelving over 40 m
  inside the shore.
- **The banks**: the ground stands 30 cm over the water out to an 8 m lip, then rises or falls to
  the ground round it no steeper than 0.6, out to 80 m past the lip, so the water stands in its
  shore and a lake set lower than its ground is cut into it. The trees in it are felled.
- **Drawn**: every laid lake through `app/lakes.hpp`, each with its own ice sheet
  (`freeze_water` keeps one a body), inside its shore's mask. `make lab LAB=world
  ARGS="--face=alpine-1 --views=tarn-high --day=200"` shows a face's largest lake open in
  summer; `--day=40` frozen.

## A real face's streams (`games/fall_line/kits/mountain/tarn/brook.hpp`, M24l5)

A real face's running water comes off the open map data with its lakes (`HintStream`, baked by
the same `--water` bake): every brook and river the map draws as a line (`waterway` stream or
river; a culvert's or a tunnel's length, a canal and a ditch are not), each its longest run on
the face's square, turned to run top first by the face's heights, thinned to 4 m and kept from
150 m, the longest 48 a face. They ride after the lakes in a face's packed hints (a lakes' count
of 0 written before them where a face has streams and no lake), so the hints baked before are
kept bit for bit where a face has none.

- **The line** (`mapped_streams`): the mapped line read every 4 m, its surface falling and never
  climbing, at each point the lower of the last point's and the ground's less a sink (0.8 m for a
  brook, 1.6 m for a river), so the water runs in a bed of its own. Where the generator's ground
  rises more than 3 m over that (a spur the real stream does not cross) or the line runs into a
  laid lake, the stream is buried and the line breaks; each run of 60 m or more is a stream.
- **The channel**: a brook 3 m bank to bank and 0.5 m deep, a river 12 m and 1.5 m.
- **The ice** (`stream_ice`): a still lake's at the stream's top. A brook with any ice is frozen
  over and snowed in, a river only where that ice would bear a skier.
- **The bed** (`lay_stream`): open water is cut across its channel and half a grid cell past
  each edge, shelving to its depth mid-stream; the banks stand 25 cm over the water and grade to
  the ground no steeper than 0.8 out to 12 m. A frozen stream is a shallow gully under the snow,
  60 % of its depth over twice its width, never down to the water. The trees in the channel and
  within 1.5 m of it are felled.
- **Drawn**: every open stream a channel (`water::add_river`, its bed the laid ground) through
  `app/lakes.hpp`, its ribbon built once when the frame is made (`render/water_stream.hpp`, which
  now reads 64 bodies' optics a frame). `make lab LAB=world ARGS="--face=alpine-1
  --views=stream,stream-high --day=200"` follows a face's longest stream in summer; `--day=40`
  shows its gully under the snow.

## The valley's reservoir (`games/fall_line/kits/mountain/tarn/reservoir.hpp`, M24l5)

A dealt map has no mapped water, so the free ride builds a reservoir after its tarn: an earth
dam across one of the mountain's valleys and the water it holds (`MapLake` in `Level::lakes`,
`MapDam` in `Level::dams`). The generator builds no water, so no dealt map moves; `free_map`
lays it.

- **The site** (`find_reservoir`): every 32 m of the mountain's lower 60 % (above the hub) is
  tried as the middle of a dam across the ground's fall, at 8, 12, 18, 25 and 35 m over that
  ground: the crest runs both ways along the contour until the valley's sides rise to it, 420 m
  at most. The water stands 2 m under the crest, and the ground under it is flooded from just
  upstream on an 8 m grid: the flood must not run round the dam's ends or off the map, must
  stay 30 m clear of every run, ski route, lift, the hub and a laid lake, and must cover 3 to
  60 ha. The site that floods the most is kept.
- **The shore**: the flooded cells' outline thinned to 5 m; its centroid and its circle's radius
  as a mapped lake's.
- **The dam** (`lay_reservoir`): an earth bank 8 m across its crest, its faces falling 1 in 2 to
  the ground and run on 10 m into the valley's sides; the trees on it felled. Seed 38's holds
  3.9 ha behind a 392 m crest 35 m over its valley.
- **The water**: the flooded ground already lies under it; ice that bears fills the shore flat,
  as a frozen tarn's. Drawn through `app/lakes.hpp` like every lake. `make lab LAB=world
  ARGS="--reservoir --views=reservoir,reservoir-high --day=200"` looks up it from the dam's
  crest and from over the valley below; `--day=40` frozen.

## Determinism (G1)

Wind, waves, channels and optics are pure functions of their data and the time: nothing to
step, nothing to send over the network, the same bits on every machine. Floating bodies and
flow regions are stepped state, in doubles, `core/libm` only, with a fixed step and a fixed
order, held by golden tables; a flow region's state is the game's to snapshot. Everything
the GPU adds (the FFT detail, the ripples, the foam's history, the particles) is drawn only and
never read back by the simulation.

## Labs (G9)

| Lab | Kind | Row | What it shows |
| --- | --- | --- | --- |
| `wind` | picture | M24a | The gust series for three grounds with the intensity asked and measured and the gust factor, the log profile over each ground, a sheltered field's plan with a downwash and a whirl, the sources' decay (the mountain's wind is held bit for bit by its golden) |
| `waves` | picture | M24b | The spectrum for a sweep of winds and fetches against the growth laws, the components laid, the height series at a point (measured Hs and Tp against the asked ones), plan maps of the surface, the breaking shares |
| `fetch` | picture | M24b | A body's fetch and its sea per point, for a lake, a fjord, a coast |
| `float` | scenario | M24c, M24i | A box, a log, a ball, a hull and a sled skipping: immersion, heave and its period against theory, the drift on a current; a hull's wake in plan at two speeds with Kelvin's crest lines over it, and its arms' angle measured at four speeds |
| `swim` | scenario | M24d | Every preset side by side: the classic's scripted trajectories, the idle sink, the jump out; the clothed skier's sink over minutes, the cold's stages; the default swimmer |
| `water-colour` | picture | M24e | Every look's swatches over depth and bed, in sun and shade, from above and below; visibility per look |
| `flow` | picture | M24f | Dam break against the analytic solution, a basin emptying through a breach against Torricelli, a river to steady state, a waterfall's sheet; depth filmstrips; the volume held |
| `gpu-water` | picture | M24g, M24g2, M24i, M36d | Named views: the calm mirror, a windy lake, the sea at several Beaufort forces, surf on a beach, a boat's wake from behind and from the side, crates dropped in, the lake in a light and a heavy rain, a river, a waterfall, sunset glitter, night; the distance-band diff |
| `lake` | picture | M24g, M24h, M51f | Fall Line's own frame with a tarn on a seed: from the shore, from over it, into the sun, in a fresh wind, at the day's end, under it and looking up from under it, frozen |
| `tarn-ride` | drive | M24l3, M24l4 | A skier onto seed 38's open tarn from its south bank at a ladder of speeds: how he met the water, how far he skimmed, where he went in, his time in the water and the metres swum, how it ended; the tarn from above with every ride's line, white on skis, yellow skimming, blue swimming. Then the snowmobile from the same bank, coasting at a ladder of its own and once flat out: the same table and a second picture, orange planing |
| `tarn` | picture | M24l, M24l3 | The free ride's tarn on a seed in the game's frame: on the map's day, open, under thin black ice, frozen to bear a skier and thawing over a moat, from below its lip and from high over it; its site, surface, ice and thaw as rows |
| `gpu-underwater` | picture | M24h, M24h3 | Every look's view round a scene under water, the presets, Snell's window measured by ring means, the caustics and the shafts each off beside on (each must add contrast), a dive through the surface |
| `gpu-plunge` | picture | M24h2 | A first-person player in the classic move jumping off a bank into a dirty pond: the plunge from his eyes, the splash from the bank (crater, crown, jet, rings), under the water, surfacing through the waterline into the wet lens; four bodies of different mass dropped in; the player straight in against running in; the entry's numbers |
| `water-lod` | picture | M24f, M24g | The tiers round an actor and round the camera as maps; a flow region coarsened and refined with its volume held; the picture diff per distance band across a slow fly-out (no band pops); the cost against distance |
| `water-audition` | sound | M24j | Every water voice, metered and written as WAV: the bank, splashes from a pebble to a boulder, eleven places (a calm and a fresh lake from the shore, a boat and under it, a gale on a beach, a slow river and a stream, a waterfall from 15 and 60 m and under its pool, nowhere), the roar against distance beside 1 / r, a swim |
| `rain-audition` | sim | M36d | The rain's sound metered and written as WAV: a drizzle, a light rain and a downpour in the open and by a lake, the downpour under a roof, a blizzard and still snow; each voice's level against the rate |
| `water-cost` | bench | M24f, M24g | The CPU's costs per step (sample, floats, the flow grid) and the GPU's per pass |
| `free --water` | drive | M24l3 | Fall Line: the bot near and into water on the free ride |
| `real-hints` | picture | M24l2, M24l5 | Each real face's lifts, pistes, woods, lakes (the lakes' count and area) and streams (their count and length); a face named alone drawn with its lakes in blue and its streams in cyan; `--bake --water` reads the water off the open map data into the tree's hints |
| `world --face` | picture | M24l2, M24l5 | Fall Line's frame on a real face's ski area with its mapped lakes and streams laid, iced by `--day`; the `tarn` views frame the largest lake, the `stream` views follow the longest stream; `--reservoir` lays a dealt map's reservoir and the `reservoir` views look up it from its dam |
| `gpu-portal-water` | picture | M143 | A teleporter's standing water: straight on, aslant, reaching for somebody, a tenth of a second after a shot and after somebody went in, and as a round column; the ring's height, the drops and the reach by distance as rows; any scene file's portals with `--scene`, `--what` and `--film` |
| `liquids`, `gpu-lava`, `gpu-slime` | picture | M30 | The other liquids: lava and slime (`docs/liquids.md` § Labs) |

## Sources

The numbers above come from: the fetch-limited spectrum (Hasselmann et al. 1973, JONSWAP),
the fully developed sea (Pierson and Moskowitz 1964), the depth correction (Bouws et al. 1985,
TMA), the fetch laws and the effective fetch (the US Army Shore Protection Manual, 1984),
linear wave theory and Stokes' second order, the statistical FFT ocean (Tessendorf, Simulating
Ocean Water, 2001), filtering wave slopes into the lighting (Bruneton, Neyret and Holzschuch
2010), flow maps in two phases (Vlachos 2010), the flux form of the shallow-water equations
(O'Brien and Hodgins 1995; Mei, Decaudin and Hu 2007) and their validation cases (Ritter's dam
break, Torricelli's law), planing (Savitsky 1964), the absorption of pure water (Pope and Fry
1997), dissolved organic matter and phytoplankton (Bricaud et al. 1981, 1995), particle
scattering (Gordon and Morel), shallow-water reflectance (Maritorena et al. 1994; Lee et al.
1998), and cold-water immersion (Tipton; Golden and Tipton, Essentials of Sea Survival).

## Not taken

- **A height-field grid for splashes and ripples.** The common cheap answer to a body falling in is
  a small grid of heights round it stepped by the wave equation (or by a convolution kernel that
  disperses each wavelength at its own speed). It costs a grid and a step for every splash every
  frame, needs absorbing edges, and its shortest waves are its cells. The rings are evaluated only
  where a vertex or a pixel asks, already disperse every length at its own speed, and the near
  field a grid would capture (the cavity and its jet) is one closed form on the same ring
  (`entry.hpp`).
- **SPH or FLIP for the simulation.** Full 3D particle fluids are the right tool for a glass of
  water and the wrong one for a lake: their cost grows with the volume, they are hard to make
  bit-deterministic across threads, and a game's water is almost all surface. The 2.5D grid
  takes the floods, breaches and rivers; particles are used only for what is drawn (spray, mist,
  splashes).
- **FFT for the simulation.** A deterministic CPU FFT would work, but a probe needs the height
  at a point, not a tile, and 16–32 components evaluated where asked cost less than a tile per
  step and need no inversion of the choppy displacement.
- **Gerstner waves for the simulation.** Their horizontal displacement makes the height at a
  point an inversion; the second-order form gives the same crest shape as a plain function.
- **Planar reflections.** A second render of the world for each plane; screen-space
  reflections with the sky and horizon behind them cost a fraction and work on waves.
