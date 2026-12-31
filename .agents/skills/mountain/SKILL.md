---
name: mountain
description: "Use for games/fall_line/kits/mountain in gameengine2: the generated ski mountain any game on one links. The world generator (mapgen: generate_level, the terrain, the piste, kickers, cliffs, the forest, the day and the weather, the gates, versions, level_digest), the rule book every finished map is held to (analysis: analyze_level), and the mountain as drawn (app: the snow's material, its corduroy, relief, wrap, glitter and glare)."
---

# The mountain plugin

`games/fall_line/kits/mountain/` (`ge_mountain`, namespace `ge::mountain`) turns a seed into a clean ski
mountain. It depends on the engine's core only (`ge_add_genre(mountain ENGINE core)`) and on no
plugin: a game on a generated snow mountain links it whatever it rides down it, so it never
learns about the rider. It speaks the ski world's words (piste, gate, kicker, tree line), never
one game's: which maps a game races, its modes and its strings stay in the game.

- `mountain/mapgen/` (`ge::mountain::mapgen`): `generate_level(seed, opts)` returns the `Level`
  (`types.hpp`): the heightfield, the open piste (a point every 2 m), the checkpoints (start
  gate to finish), the spawn and grid, the trees, the kickers, the sun and the weather. Each
  attempt draws off `sub_seed(seed, attempt)` in a fixed order and is accepted only if
  `analysis::analyze_level` finds it clean. `versions.hpp` says which generator built a map;
  `digest.hpp` is `level_digest`.
- `mountain/analysis/` (`ge::mountain::analysis`): the rule book (`mapgen/rules.hpp`, the
  R-rules) re-checked on the finished map, reading only what the `Level` publishes.
- A SKI AREA RACED AS A MAP (version 8): the build (`resort_build.hpp`) runs its stages, then
  `resort_level.hpp` moves the grids and woods out of the attempt ONCE into a base map
  (`resort_base`) and stands each course up on it in place (`set_course`: the course's line, its
  slalom gates from `course_gates.hpp`, its own day from `course_day.hpp`, the kickers and drops
  it skis named by its arc). `generate.cpp` holds the area to `analysis::analyze_resort` on the
  first course's map, each course to `analysis::analyze_course` (one that fails is not offered),
  and races `choose_course`'s pick (`GenerateOptions::course`, `grade`, else `deal_grade`).
  `analyze_level` answers both on a map with a `resort`; `analysis/shared.hpp` holds the checks
  every map shares (the start line, the day, the weather).
- A RACE COURSE SET OVER A BUILT MAP (R31–, the rule book's numbers in
  `discipline_rules.hpp`): `course_prep.hpp` prepares the hill for any discipline (the piste's
  kickers levelled, the start drop, groomed, combed, the woods cut), and each discipline sets its
  course over it as a new map whose `Level::race` names it and keeps the map it was set over
  (`RaceCourse::base`, so a second run is set over the same mountain). `slalom.hpp` is the slalom
  (R31); `speed_events.hpp` the downhill (R32), the super-G (R33) and the giant slalom (R36),
  their racing line, gate spacing and speed trap from `speed_course.hpp` (the crests shaved round
  by `course_prep`); `speed_ski.hpp` the speed-skiing track (R34), a track of its own searched
  and cut straight down the face, which REPLACES the map's `track`; `ski_cross.hpp` the ski cross
  (R35), a course BUILT on a stretch of the piste (its own weaving line, berms banked into the
  ground, rollers, jumps and step-downs built onto its profile), which replaces it too. `analysis/race.hpp` holds a course to its discipline's rule; `analyze_level` answers it
  on a map with a `race`.
- THE TERRAIN PARK (R20, `rules::trick`), only on a map asked for with
  `GenerateOptions::tricks`: `park.hpp` plans the kickers down a line (`plan_park`: the three
  sizes in turn, clear of the line's kickers, drops, drifts and gates) and stamps them into the
  finished ground (`stamp_park`). On the single piste the park is planned inside the attempt,
  before the drifts, and an attempt whose piste carries none is refused; on a ski area
  `set_parked_course` (`resort_level.hpp`) plans it down a course first and sets the course's
  gates round it (`course_gates` with the park as zones), and an area none of whose courses
  carries one is refused unless a course was asked for. `analysis/park.cpp` (`check_park`)
  holds the finished park; a map built without tricks moves by nothing.
- THE SKI ROUTES (R42, `resort_rules::route`), from v9 on: `ski_routes.hpp` (`lay_ski_routes`)
  finds the ORANGE lines on a built ski area, two cheapest-path searches over a grid of squares
  (from every chair's and gondola's top, and back from every run) joined through one square
  steeper than a black; v9 lays the shortest line, v10 the WILD one (a step's cost by the woods,
  the edges and the cliff faces it crosses, drops over crags, the line threaded between the
  trunks). `route_features.hpp` then fells the trunks on a wild line and cuts its jumps
  (`O1…`, `Kicker::route`) and their gaps into the ground. `generate.cpp` (`lay_routes`) lays
  them on the attempt's base map BEFORE the area is analysed, so `analysis/routes.cpp`
  (`check_routes`) and every other rule hold the map with them; the jumps ride on
  `ResortAttempt::route_kickers` into every course set. A map from v8 or before carries none,
  and the digest reads routes only where there are some.
- A FREESTYLE VENUE BUILT ON A MAP (R37 onward, the rule book's numbers in `venue_rules.hpp`):
  `straight_venue.hpp` searches a straight line of its own down the face where a profile designed
  off the horizontal cuts and fills least (`find_line`) and grades the ground to it (`grade_venue`:
  eased out, groomed, the woods and the arena cleared, lowered under a raised stretch). THE SKI
  JUMPING HILL (R43, `ski_jump.hpp`): `ski_jump_profile` builds each hill (`JumpHill::large`,
  `normal`) element by element from the construction norm's formulas over its row's free choices,
  the same on every map; `set_ski_jump` sets it over a map as a new map whose `Level::ski_jump`
  names it and keeps the map under it (`SkiJumpHill::base`). The hill is an ANALYTIC surface
  (`Level::venue`): `ground_at` and `normal_at` answer off its profile inside its width (only the
  deck up the raised in-run), and the grid under it is cut to it, never above it. Any course or
  hill already on the map is set over the map under it (`original_of`).
- THE REAL FACES (R25, M4d): 114 stretches of real ski mountains, each 4×4 km from its summit
  ridge to its valley floor, turned so the fall line runs down the map and laid 1:1.
  `real_face_crops.hpp` is the table (each face's id, region, place, middle and bearing);
  `real_face.hpp` decodes a face's kept grid (126×126 samples 32 m apart, on 0.5 m steps over its
  floor, second-differenced, zig-zag varints, base64) and samples it bicubically
  (`face_height`), and turns a map point to the globe and back. The grids are GENERATED into
  `real_faces/` (a file a face and `index.cpp`) by the `real-faces` lab's bake
  (`--bake --fetch --write`, from the repository's root): the free Copernicus 30 m elevation
  model read off its public bucket with `curl` into the gitignored `.cache/dem/`, through the
  labs' GeoTIFF reader (`labs/dem_tiles.hpp`) and inflater (`engine/assets/inflate.hpp`). Never
  edit a face's file by hand; a crop moved is a face baked again and its golden row rewritten.
  A face is BUILT ON by `GenerateOptions::face` (its region the map's, `massif::real::attempts`
  attempts): `plan_massif` reads it (`read_face`: the summit ridge down to its brow, the peak,
  shoulder and valley on the real sides, the floor and the face's own profile) and every draw is
  still made, so the stream runs on as on a dealt massif; the height is `face_lift`, the real one
  over the floor fading onto the profile on the valley floor. The rule book bends where a real
  mountain is not a dealt one: every bend is a number in `massif::real::least`, read where the
  dealt rule is (`grade_face`, `ramp_fit`, `ChainMost`, `place_start`'s `face`,
  `StationGround::level`, the drags' and access's `slack`, the analysis's `level.face`). A new
  bend is a number there and a branch beside the dealt rule's, never a second code path.
- THE REAL FACES' HINTS (R25, M4d3): the real ski area on each face, off OpenStreetMap (ODbL;
  the notice is in every generated file). `real_hints.hpp` holds a face's real lifts (chair,
  gondola, drag; their ends on a 2 m grain), its pistes (signed colour, bends top first thinned to
  6 m, the width of the piste's area at each) and its woods by height (eight bands of cover over
  the face's heights and a tree line, or none where the map draws no forest), packed as zig-zag
  varints in base64 (`packed.hpp`, shared with the faces' grids). They are GENERATED into
  `real_hints/` by the `real-hints` lab's bake (`--bake --fetch --write`): the map API read with
  `curl` (`labs/fetch.hpp`) into the gitignored `.cache/osm/`, a polite wait between calls, a
  relation's missing members fetched whole (`labs/osm_data.hpp`). The generator LEANS on them on
  the first `massif::real::hinted` attempts (`GenerateOptions::hints`, on by default):
  `real_lean.hpp` moves the stations and lifts onto the real ones within reach, lays a piste
  slot on the real piste leaving nearest its start (its colour, its line through `follow`, its
  width through `width_at`) or steers it through a real piste's bends (`via`), and bills a run its
  real piste's colour within `least::billed` of what it measures (the analysis holds the same).
  The face's woods scale R14's curve by the real cover at each height (`resort_courses.cpp`), and
  their line is the map's tree line. Every lean is a pure function of the hints and draws nothing,
  so the stream runs on as without them; the walk's last `via::last` tries drop the steering.

## The lifts run (`mountain/lifts`, M13a2)

`games/fall_line/kits/mountain/lifts/lift_loop.hpp` (`ge::mountain::lifts`, built into `ge_mountain`) is how
any game on the ski area finds a lift's carriers: `plan_lift` once a lift (`lift_plans` once a
map), then `carrier_at(plan, k, t)` and `carrier_place`, a pure function of the clock that is
never stepped and never stored, so a run, a replay and a picture agree. A detachable (a chair,
a gondola) slows its carriers through its terminals on a clock tabled every `kClockStep` m of
loop, so they are spaced evenly in TIME and bunch in the stations. The load zone's middle, the
gauge and where a rider is let go are the generator's (`lift_look`, `let_go_of` in
`mapgen/lift_line.hpp`), read and never restated. `tests/mountain_lift_loop_test.cpp` holds it on
three hand-built lifts; the game's ride over it is the `sim` skill's (`lift-ride` lab).

## The village's streets (`mountain/village`, M13g)

`games/fall_line/kits/mountain/village/` (`ge::mountain::village`, built into `ge_mountain`) lays a ski area's
village on the valley floor below the hub: `plan_streets(level, pads)` is a pure function of the
map off hashes of its seed (`pick`), never a stream, so no map's digest moves for it. The plan is
a loop (the main street along the hub's valley edge, the back street behind it, cross streets at
both ends and between), one or two roads out off the map's edge, the square below the main lift
and the day car park with its aisles; candidates are tried round the village's point and at three
spans, and the first whose loop, square and road clear everything stands. Every number, from the
cross-sections to the clearances, is `street_rules.hpp`'s. A street keeps off the runs, the lifts'
lines, stations and queue lanes, the hub, the tunnels, the gates, the start, the finish, the
kickers and the `pads` the game names (the machines' spots belong to the game, which passes
them). `bake_ground` paints the plan onto a metre grid (`Ground`: road, street, felled, garden)
and `felled_trees` reads which of the map's trees go. The caller keeps the plan; nothing stores it
on the `Level`. `tests/mountain_village_test.cpp` holds the loop, the clearances, the graph, the
ground and the reference seeds' golden; the `village` lab draws it.

## A tarn (`mountain/tarn`, M24l)

The generator lays no water; a game lays it after, as a `MapLake` in `Level::lakes`, so no dealt
map moves. `find_tarn(level, radius)` takes the flattest open site in the 0.45-0.85 band of the
mountain's height whose reshaped reach (twice the shore out, `kTarnBulge`) is `kTarnClear` m clear
of every run, route and lift line; the surface is the lobed shore's lowest ground (`reach_of`), so
the slope above is cut into a headwall. `lay_tarn` reads the ice off `winter_days` and
`air::lake_ice`: ice that `bears` a skier is filled flat (`dig_basin(..., flat)`), anything thinner
dug into a bowl. `on_lake` and `shore_of` read the same shape. Fall Line's free ride lays one
(`sim/free.cpp`); `tests/mountain_tarn_test.cpp` holds the site, the winter, the fill and the bowl.

A REAL FACE'S LAKES (`mountain/tarn/mapped.hpp`, M24l2) are its hints' `HintLake`s, baked off the
open map data by `real-hints --bake --water` (which keeps the tree's lifts, pistes and woods and
adds only the lakes, so no face's ski area moves). `lay_mapped_lakes` lays them as the tarn is
laid, but a mapped shore is a polygon (`MapLake::shore`, read by `shore_of`, `on_lake`,
`reach_of`) and the generator's ground under it is NOT the elevation model's flat lake: its
surface is set at the ground's lowest 30 % inside the shore, the rest cut to it, and the banks
graded to the ground round it no steeper than 0.6. `tests/mountain_mapped_test.cpp` holds the
fill, the bowl and the banks on alpine-1.

A REAL FACE'S STREAMS (`mountain/tarn/brook.hpp`, M24l5) are its hints' `HintStream`s, baked by the
same `--water` bake (the labs' `osm_water.hpp`'s `streams_of`), riding after the lakes in the
packed hints. `lay_mapped_streams` lays them AFTER the lakes: the surface falls and never climbs
(the running minimum of the ground less a sink), and where the generator's ground rises more than
`kDeepestCut` over it, or a laid lake swallows it, the line breaks into streams of their own. Open
water is cut half a grid cell past each edge (the ground read between nodes must lie under a 3 m
brook on a 2 m grid); a frozen stream is a gully that never reaches the water.
`tests/mountain_brook_test.cpp` holds the line, the bed and the gully on alpine-1.

THE VALLEY'S RESERVOIR (`mountain/tarn/reservoir.hpp`, M24l5) is a dealt map's: `find_reservoir`
tries a dam across the ground's fall every 32 m of the lower mountain at five heights, runs the
crest along the contour until the sides rise to it, and FLOODS the ground behind it on an 8 m grid
(`kept` marks what must stay dry; a flood that runs round the dam's ends or off the map is a
leak). The generated mountain's valleys are steep and short, so the reservoirs come out small
(3 to 6 ha over the seeds tried) and the water behind a sill can stand far deeper than the dam is
high: the ground upstream of a site can lie lower than the site. `free_map` lays it after the
tarn, so it must keep clear of the tarn (`Level::lakes` is read).

## The village's traffic (`mountain/village`, M13h)

`furnish_streets` (`furniture.hpp`) reads the street plan for what drives and parks on it: the
lanes (lane `2k` is street `k`'s +1, `2k + 1` its -1, `lane_of`; right-hand, so a +1 lane is on
the street's left), the loop round the village, the crossings, the kerbside and car park bays and
the bus stop. `plan_traffic` (`traffic.hpp`) deals off hashes of the seed on `kTrafficSalt`,
never a stream: the bus first, then the visitors to car park bays, the cars through, the loop's
cars each way and the cyclists. Every route is the line its REAR AXLE follows
(`traffic_route.hpp`: the lanes' offset lines joined round the corners by cubics, laid every half
metre, the speed eased for each bend by its sideways pull and integrated once into the time at
every point) and comes round in a whole fraction of `traffic::kPeriod`; each vehicle is placed at
the first dealt phase whose whole period, sampled every `kSample`, keeps its room (its body, the
gap it keeps ahead) clear of every vehicle placed before it, or is left off. A car and a cyclist
on one lane are the one meeting not held apart: `vehicle_at` swings the car out round him. Bays
any vehicle's body sweeps are never parked in. `vehicle_at(level, plan, k, t)` is a pure function
of the clock, as a lift's carriers are; nothing is stepped or stored on a game's state. Every
number is `traffic_rules.hpp`'s. `tests/mountain_traffic_test.cpp` holds the period, the kinds,
the bays, no overlap over the whole period, the speeds, the bus at its stop and the golden; the
`traffic` lab draws the routes and four moments. Where a building pulls cars to a kerb is not
built (there are no buildings yet): every kerb's bay takes the same share.

## The mountain as drawn (`mountain/app`, M8)

`games/fall_line/kits/mountain/app/` (`ge_mountain_app`, namespace `ge::mountain::app`, built only with the
GPU: `APP render gpu`) is what any game on a snow mountain draws the mountain with. Nothing in
it moves the ground the simulation skis on; every term is light.

- THE SNOW'S MATERIAL (`snow.hpp`, `snow.wgsl`): the terrain's `fs_main` over the engine's
  `render/wgsl/terrain_draw.wgsl` (`TerrainSource::shader` and `material`, the `render` skill).
  The game keeps its colours (the albedo it hands the terrain); the material is what the snow
  does to the light. Its ground map (`bake_snow_ground`, baked once a map): the packed share, the
  rock share (`rock_share` of the slope, which the game's albedo reads too, so the two agree),
  and the piste's direction as the DOUBLED angle (a comb line has no front and back), faded to
  nought over 4 m inside the piste's edge. The shader's terms, each with a gain in `SnowLook`
  (1 the tuned look, 0 none of it): the relief (swells and grain on the loose snow, a broken face
  on rock), the corduroy (14 cm a rib, worn in patches) and the lanes (5.2 m a swath) across the
  piste's way, the wrap's blue terminator, the glare (forward scatter, harder on the piste) and
  the glitter (one crystal at most a cell, a point, written to the reactive mask).
- THE TRAIL MAP (`trails.hpp`, `trails.wgsl`, M8b): every track laid this run. A coarse RGBA8 map
  over the whole map and a fine window round the camera; each texel the groove's depth and the
  berm's height as roots of their channels' full scale, and the pressed floor. A stamp is a
  capsule (the prints are `skier/app/tracks.hpp`'s, the `skier` skill) drawn as an instanced quad
  with MAX blending, so stamps never race and a groove ridden twice keeps the deeper. The window
  moves when the camera leaves its middle half and is REDRAWN from the stamps' history (filed in
  32 m buckets by their centres), never copied: a track laid out of the window comes back sharp.
  The game converts its prints to `TrailStamp`s and hands them over (`add_trail_stamps`); each
  frame `prepare_trails` (the window, the uploads; an overflow past `capacity` drawn in command
  buffers of its own) and `encode_trails` (two passes that always open: an empty compute pass
  when there is nothing to stamp). The snow's material reads both maps (`create_snow`'s `trails`;
  without one it binds a clear texel): the slope of berm less depth across the larger of a texel
  and the pixel's footprint, the trough's shade, the pressed floor smooth, and no berm inside a
  groove. Judge it with the `trails` lab (the outside groove deeper through a turn, read back from
  the map; a racer's track still there when another comes down it) and the `world` lab's moments.
- EVERY TERM FADES BY THE PIXEL'S FOOTPRINT (`foot`, m a pixel, from `fwidth` taken once at the
  top of `fs_main`, in uniform control flow), never by distance alone: a term whose wavelength a
  pixel spans a quarter of is aliasing, at any resolution and field of view.
- To judge it: the `snow` lab (the close views, each PLAIN with every gain at nought beside
  SNOW, at 10, 12 and 14 h) and the `world` lab's `corduroy`, `powder` and `glitter` views. A
  close view finds a spot in the sun past the mountain and the trees (`views.cpp`'s `snow_spot`);
  judge the material only where the sun is on the snow, because in shade only the relief and
  the sky's light are left.

## Order of work (docs/goals.md M4a to M4d)

1. Bottom-up: types, query (nearest track point), the steps, the compile, then generate.
2. Tests: `tests/mountain_generate_test.cpp` against `tests/golden/mountain_generate.txt`
   (`make golden-libm`): `level_digest`, every grid and every section of the level over a
   spread of seeds, including seeds whose first attempts are refused.
3. M4b adds the ski area, M4c the ski routes, M4d the real faces. Each lands here.

## Rules

- The order of draws inside an attempt is fixed. It is part of every digest.
- A generator change that moves what a seed builds is a new version row (`versions.hpp`);
  never a regenerated golden.
- The generator and the analysis read one rule book and share nothing else.
- A game's lists of which seeds it races belong to the game; their digests are this plugin's
  tests.
- **A feature the map must carry is a condition of the attempt**, planned inside it before
  whatever is dealt round it (the park before the drifts: 9 of 30 pistes carried one when laid on
  the accepted map, 30 of 30 inside the attempt) and before the analysis that must hold it (the
  routes fell trunks and cut jumps, so they go on the base map after `resort_base` and before
  `analyze_resort`). The attempt is refused when it does not fit. Then sweep the attempts taken
  with and without it.
- **A long stage is a function over the attempt struct** (`ResortAttempt`, one function a stage
  returning `StageResult`); the test hashes each section the attempt holds and names the first
  that moves. Walked runs live in a `std::deque`: the network index keeps pointers into them.
- **What is cut into a heightfield is cut wider than its check reads.** A bilinear read at a
  feature's end reaches a cell or more behind it, so grade two cells past each end, continuing the
  profile's pitch. Geometry finer than the 2 m grid (a jump's table edge, a 300 m landing radius)
  answers `ground_at` and `normal_at` off its own profile (`Level::venue`), with the grid cut
  below it. A coarse grid decides WHERE a thing may stand; what it stands ON (a building's floor)
  is read at the ground's own resolution, every metre.
- **A spatial question is bounded by how far it cares.** `nearest_within` with a reach answers a
  far tree at once (the slalom's tree check went from 6 s to milliseconds); a ring walk clamps
  each ring to the occupied box, which keeps the visit order and the tie rule. A new spatial index
  keeps its occupied box too.
- **A rule a setter keeps by stepping off is checked against the same rule**: a gate stepped off
  one jump landed on the next jump's lip, which only a 30-seed sweep found.
- **A plugin planner takes the game's places as arguments** (`plan_streets(level, pads)`), never
  looks them up, and its tests stand such a place where a street would run.
- **A course of its own over a piste is sized by its own geometry**: the ski cross measures a
  stretch by the chords its line is laid on, not by the piste's arc plus a fudge factor.

## Labs

`games/fall_line/kits/mountain/labs/`: `level` (the map from above, captioned, with its gate table),
`analyze` (the rule book over seeds, `--refusals` for why attempts were thrown away; both take
`--version=1,8`, the single piste and a ski area's race map) and
`mapgen-cost` (`PRESET=release`), and for the ski area `resort` (the area from above and its
courses, with its lifts, runs and courses as tables and the attempts tried) and `junctions`
(where the groomed snow steps where runs meet, the worst drawn as relief), and `village` (the
village's streets, the ground under them and the trees felled, over seeds) and `traffic` (the
village's routes and four moments of its traffic). A change to mapgen or
analysis runs `level` and `analyze` before and after (`--tag=before`, then `--compare=before`);
a change to the ski area's build runs `resort`, `junctions`, `village` and `traffic` the same way, and a change to a
discipline runs its lab (`slalom`: both runs straightened, the map from above, the gate table;
`speed-events`: the downhill, super-G and both giant slalom runs straightened, with their
jumps, nets and speed trap; `speed-ski`: the track's profile from the side and the map from
above; `ski-cross`: the course close up, its profile with the mean fall taken out, the map). A
change to the terrain park runs `park` (the park close up, its profile, the map) at
`--version=1,8`; a change to the ski routes runs `routes` (the area with its routes, each route
close up and from the side, the routes' table) at `--version=9,10`; a change to a venue or the ski
jumping hill runs `skijump-hills` (each hill's earth moved, tower and arena as a table, its
profile at true scale from the side, the map) at `--version=1,9`; a change to the real faces' crops,
their codec or their bake runs `real-faces` (the table of every face and the sheet; with `--bake`,
the samples each bake moves against the tree's); a change to the hints' codec or their bake runs
`real-hints` (every face's lifts, pistes and woods as a table, a face named alone drawn over its
heights; with `--bake`, each face's bytes against the tree's); a change to the face's massif or to any rule a
real face bends or to how it leans on its hints runs `real-maps` over every face (`--faces=all`,
about ten minutes on one core; split the faces over processes) before and after, and no face may
stop building; its `off real m` column (and `--hints=0` beside it) says how near the runs lie to
the real pistes. The `labs` skill owns how. A change to the snow's material runs `snow` (and `world --views=corduroy,powder,glitter
--hour=12`) before and after, and `profile --snow=0` beside `profile` for its cost.
