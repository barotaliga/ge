# The performance ledger

Every speed-up lands a row here: what changed, the cost before and after, and how it was
measured. The budgets and the proofs a speed-up owes are the `perf` skill's. A row's numbers
are wall time on the machine named, so compare rows on one machine only.

## Threaded bakes

Measured with `make lab LAB=parallel-cost PRESET=release` (a five-point stencil over square
grids, the median of 15 batches a point), the median of three runs of each build alternated, in
the 4-core Linux x86-64 container. Every grid's output hash the same on every worker count, and
every level digest unchanged.

| Change | Empty call, 8 workers | 64² grid, 8 workers | 256² grid, 8 workers | 1024² grid, 8 workers | Ski area (v10) | Where |
| --- | --- | --- | --- | --- | --- | --- |
| `parallel_bands` on a persistent pool (the caller and up to 7 workers, started once, each taking the next band; a short spin between calls, then sleep) instead of a thread a band each call | 357 µs → 1.4 µs | 368 µs → 3.6 µs (1 worker: 6.4 µs) | 436 µs → 39 µs (1 worker: 99 µs) | 1269 µs → 765 µs | 1312 ms → 1232 ms (−6%, A/B three times) | `engine/core/parallel.hpp`, `parallel.cpp` |

Before, a call started and joined a thread a band: about 60 µs a thread here, so on any grid
under about 512² rows eight workers lost to one. A grid of 16² (0.4 µs on one thread) still
loses on a pool (2.6 µs: a wake-up costs more than the work), so a caller that bakes grids that
small passes `workers = 1`.

## Map generation

Measured with `make lab LAB=mapgen-cost PRESET=release ARGS="--seeds=38,7,1 --reps=5
--version=<v>"`, the mean of each seed's best of five, in the 4-core Linux x86-64 container.
Every row kept every level digest (v10: `0b310d692fbf2dee`, v1: `4c49f555e1c4e253`).

| Change | v10 (ski area) | v1 (single piste) | Where |
| --- | --- | --- | --- |
| The x86-64 baseline raised to AVX2 (x86-64-v3), the compiler vectorising on its own | about −11% | | `ge_isa`, root `CMakeLists.txt` |
| The ski routes' search keeps each step's felled metres instead of walking the line through the trees on every visit | about −8% | | `games/fall_line/kits/mountain/mapgen/ski_routes.cpp` |
| The mountain's rows baked in bands on threads | about −12% | most of the v1 gain | `engine/core/parallel.hpp`, `massif.cpp`, `terrain.cpp` |
| All three, together | 2906 ms → 2154 ms (−26%) | 542 ms → 277 ms (−49%) | |
| The piste's nearest-point lookup on a dense grid over the cells it touches (was a hash map), and both it and the network index walking each ring only where it crosses the occupied cells | 2156 ms → 1543 ms (−28%) | 280 ms → 257 ms (−8%) | `query.cpp`, `net_index.hpp` |
| The ski routes: a heap entry left at a dearer cost than its square was reached at is passed over, the felled metres of every downhill step worked once on threads, the two searches run side by side, the candidate lines judged on threads (only each top's best laid again), a line refused for its length before it is laid on the snow, headings worked only for a line kept | about −17% | | `ski_routes.cpp` |
| The network index's cells hold their segments as spans of a run's consecutive ones with a box, a span too far off passed over whole; a ring walks a row only across the columns it holds segments in (a column only across its rows) | about −4% | | `net_index.hpp` |
| Readings that are pure run on threads, the answers taken in their old order: a drag lift's candidate places, the woods' scan (its draws taken first, in order), a run's nearest-segment pass over the grid by bands of rows; the walk's candidate headings and their sines worked once | about −20% | about −10% | `station_clear.cpp`, `forest.cpp`, `network_stamp.cpp`, `network.cpp` |
| All of the above, together | 1548 ms → 932 ms (−40%) | 257 ms → 224 ms (−13%) | |
| Two library calls the profile hid (they run few instructions but many cycles): a remainder whose dividend is already inside the divisor returns it (`num::mod`, every angle difference), and a wrap to 32 bits within int64's range is an integer cast (`num::to_int32`, every noise hash); the walk's heading choice weighs the heading that turns least first and passes over any whose turn alone already costs more | about −8% | | `engine/core/num.hpp`, `network.cpp` |
| `hypot` divides only the smaller side (the larger over itself is exactly 1); a power-of-two grid pitch multiplies by its exact inverse | about −2% | | `engine/core/math.hpp`, `heightfield.hpp` |
| More pure per-cell passes on threads: a run's levelling of the grid, a lane's raster; the ski routes' trunks filed once a map and the kept lines threaded through the woods side by side | about −7% | | `network_stamp.cpp`, `lanes.cpp`, `ski_routes.cpp` |
| These three, together, against the last row, side by side on one machine | 948 ms → 788 ms (−17%) | 242 ms → 223 ms (−8%) | |
| The woods' and the cliffs' "is this on a kicker or a cliff?" passes over a kicker or a cliff whose box cannot reach the point (its distance on either axis beyond the box's longest reach plus its half-width) before working its heading's sine and cosine: a box's two extents bound the distance, so no answer changes | 1324 ms → 1234 ms (−7%; 5.1% fewer instructions on seed 38) | unchanged | `kickers.cpp`, `cliffs.cpp` |
| What ran on one thread while the pool waited, found by sampling the main thread's wall time: the summit ramps' candidate lines walked side by side and weighed in their old order (the run cover answering into its own hit); the walk's heading choice passing over a heading once the look-aheads read so far, summed in the cost's own order, already make it dearer than the best (28% fewer instructions in it); the ski routes' grids read side by side and every step's cost worked once on threads for both searches; a lane's search keeping each row's cheapest cost as it is written instead of rescanning the rows | 731 ms → 665 ms (−9%, the two builds alternated three times) | unchanged | `summit_ramps.cpp`, `resort_access.cpp`, `network.cpp`, `ski_routes.cpp`, `lanes.cpp` |

The lookups' ring walks visited every cell of every ring out to the search radius, most of
them empty: a query far from any run read up to 90 rings of hash-map misses. Clamping each ring
to the box the segments lie in skips those cells and reads the occupied ones in the same order,
so the segment that wins a tie is the same and no bit moves.

A reading run on threads must keep nothing between calls. The station and woods readings each
wrote their answer into one `NetHit` the closure shared, harmless on one thread; on several the
writes raced and the maps moved (the digest changed from one run to the next). Each call now
answers into its own. A thread-sanitizer build of `mountain_resort_level_test`,
`mountain_ski_routes_test` and `core_parallel_test` reports no race.

The instruction counts (callgrind) missed the two library calls: `fmod` runs a handful of
instructions that take tens of cycles, so its cost shows only in wall time. A sampling profile
(SIGPROF over the build, the samples symbolised with `addr2line`) found it, and the A/B runs of
the two builds back to back, three times over, are how the rows above were measured: the
container's timings wander by ±5% from one run to the next.

By then a ski area spent about 450 of its 750 ms on the calling thread alone, with the pool
idle: an instruction count weighs every thread's work the same, so a pass on four threads and a
walk on one look alike in it. A wall-clock timer aimed at the main thread (a `SIGEV_THREAD_ID`
timer every 0.5 ms, the stack walked by frame pointers in a `-g -fno-omit-frame-pointer` build,
the samples split by whether they were inside `parallel_bands`) gave each stage's serial time:
the piste walk 120 ms, the woods 76 ms, the summit ramps' lines 49 ms, the links 41 ms, the
routes 39 ms, the analysis 26 ms. The row above takes the parts of those that were pure.

What approximate math is worth here was measured the same way (`docs/goals/M4e.md`). A
polynomial sine and cosine three times cheaper than the vendored ones, and a `hypot` five times
cheaper (a bare `sqrt(a*a + b*b)`), each built into the generator alone: the ski area took the
same time within the container's noise, and both moved maps (every seed's digest for the
sine, seed 38's for the `hypot`). The generator's time is in its walks over grids and indexes,
not in its arithmetic, so a cheaper function only moves bits; the gain came from not calling
the sine and cosine at all where the answer was already known.

## The frame on the GPU

Measured with `make lab LAB=profile PRESET=release ARGS="--frames=30 --tag=before"`, then
`--compare=before` (seed 38, the chase camera, three rivals), the median GPU ms of each pass on
the container's software adapter (llvmpipe): proportions, not a real GPU's times. Every row is
held by the picture diff (`labs world --compare=before`, and `trails`, `snow`, `shadows`): the
bands it reports and how far each moved.

What the terrain's colour pass spends, each term taken out alone (65 ms in all): the sun's
shadow 10 ms (the figures' tiles 6 of it), the tracks 6, the ridges' horizon 6, the micro-relief
3, the haze 2.

| Change | terrain (ms) | The look | Where |
| --- | --- | --- | --- |
| The figures' shadow tiles: a point's clip in the atlas taken once and moved per tile by an offset worked on the CPU (the view is affine), and a point outside every tile's reach skips them all | 65.2 → 62.9 | every view the same to the bit | `render/shadows.cpp`, `wgsl/sun_shadow.wgsl` |
| The tracks: past a quarter of a coarse texel a pixel the groove's slope fades out, gone by a half, and the track is one tap of the coarse map (was five, or ten in the fine window's rim) | 62.9 → 62.0 | one pixel of one view a level apart; every band at or near 100 dB | `mountain/app/snow.wgsl` |
| Both | 65.2 → 62.0 (−5%) | | |

## The sky

Measured with `make lab LAB=sky PRESET=release ARGS="--scenes=heaps,noon,overcast,clear,milky-way,moonlit
--land=none --no-stills=1 --settle=60 --bench=600 --bench-width=2560"` on an M3 Max at 2560 x 1440: the
median (and the worst) GPU ms of the sky's and the clouds' passes together over 600 frames, three
rounds of each build in turn, every round the same to 0.1 ms.

| Change | heaps | noon, two layers | overcast | moonlit cloud | Milky Way, no cloud | clear day | Where |
| --- | --- | --- | --- | --- | --- | --- | --- |
| The clouds as key frames of light: a layer marched into a dome of light shares once in 3 s, a band a frame, then blended and lit each frame, in place of a march a frame for the picture; the stars drawn as quads in place of a search of a star map in each pixel | 2.2 → 1.1 (3.1 → 2.1) | 2.4 → 1.5 (3.5 → 2.5) | 1.9 → 1.3 (2.7 → 2.3) | 2.7 → 1.8 (3.6 → 2.7) | 1.5 → 0.6 (2.3 → 1.3) | 0.3 → 0.3 (1.1 → 1.1) | `render/cloud_dome.cpp`, `clouds.wgsl`, `stars.wgsl` |

The next round, the same scenes over 600 frames, three rounds in turn (within 0.03 ms of each other).
Here the MEAN is what counts, since most frames now march nothing (their median is 0.2 to 0.3 less):

| Change | noon | overcast | moonlit cloud | heaps | Milky Way, no cloud |
| --- | --- | --- | --- | --- | --- |
| Before | 1.45 | 1.20 | 1.71 | 1.06 | 0.62 |
| The layers' slices one dispatch, not one after another; nothing worked out twice in a pixel of the sky or the cloud, nor for a disc it is not on; the sky's turn worked out by the vertex | 1.21 | 1.19 | 1.41 | 1.04 | 0.52 |
| A step of the march that adds under 0.4 % of the ray's light takes the light of the step before | 1.18 | 1.14 | 1.37 | 1.03 | 0.52 |
| Slices of four groups of rows, a quarter as often (`kLeastSlice`) | 0.98 | 0.88 | 1.17 | 0.83 | 0.52 |

A slice is some 12 000 rays, too few to fill the GPU, so it lasts as long as its longest ray: the work
in it hardly matters, how many slices follow one another does. Slices of eight gained 0.01 to 0.04 more
for a longer frame when one comes. The first row's pictures are the same to the bit, the second's
differ by a few levels of 255 at most in hardly a pixel. Tried and left out: three reads toward the
light for six behind most of a cloud (seen in the picture, 3 % of the march), 80 steps a ray for 160
(holes at the horizon), and the night without its stars (they cost 0.05 ms).

Tried and left out: the cloud lit before the sky, so the sky pass works nothing out where no light gets
by. On the software adapter the `sky` pass fell by a quarter to a third; on the M3 Max at 2560 wide it
fell by 0.02 to 0.13 ms while `clouds.march` and `clouds.lit` rose by more, and every cloudy scene was
0.08 to 0.30 ms slower. A saving measured on a software adapter is a guess until the GPU has timed it.

What is left at noon: the sky 0.5 ms, the layers lit 0.24, the shafts 0.11, the domes' march 0.08.

Painted skies, `labs sky-paint --bench=120 --sides=none --types=all` on the same machine at 1920 x
1080: the whole frame's GPU ms, medians of three rounds of each build in turn.

| Change | blaze, a lit town | blaze | embers | moss | storm | gold | starfield | Where |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Worked out from the front back: no cloud read under land or behind a thick sheet, none coloured where its cover is nothing, the curl and the first four octaves read once for the shape and its relief | 4.11 → 2.04 | 3.01 → 1.52 | 2.09 → 1.19 | 2.05 → 1.60 | 1.59 → 1.23 | 1.55 → 1.30 | 0.42 → 0.44 | `render/sky_paint.wgsl` |

## Shooter's Edge's world frame

Measured with `build/release/labs se-timedemo --basedir=<the shareware game> --demo=demo1
--size=640,360 --look=modern`, every timed frame of the demo, on the container's software adapter
(llvmpipe): proportions, not a real GPU's times. The pictures are held by the digests of
`gpu-bsp`, `se-world` and `se-timedemo` (and, while it lasted, `gpu-bsp-weather`).

| Change | bsp.shadows (median ms) | frame span (median ms) | Average fps | Where |
| --- | --- | --- | --- | --- |
| The shadow maps kept: a light's six cube faces drawn when it takes a slot, not every frame; the sun's, the zenith's and the fall's maps when their camera moves (the modern look drew up to 32 lights x 6 faces of the whole map, and two 2048² maps of it, every frame) | 438 → 0.01 (17 at p95: lights new to the eye) | 563 → 127 | 1.8 → 7.6 | `bsp/app/bsp_draw.cpp` |

What is left is the map's colour pass (`bsp`, 76 ms of the 127 here): the filtered texels, up to
160 lights a pixel and their cube shadows, and the sun's and the sky's maps.

On the M3 Max (Metal), `--size=2560,1440 --look=modern` on the shareware game's demo1, release
build, the GPU span's median over three runs each. The parts were found by switching each off in
a scratch build: every light's test in the loop 2.6 ms of 7.5, the parallax march 0.38, the
highlights 0.27, the albedo's filter taps 0.23. The first four rows draw every picture byte for
byte the same (`se-client` on e1m1 and on the fixture, against `main`'s, on the Mac).

| Change | GPU span (median ms) | Frame (median ms) | Average fps | Where |
| --- | --- | --- | --- | --- |
| A bilinear tap wraps its texel once and finds its neighbours by compare, not four wraps of two divisions each (the albedo's filter and the relief's march) | 7.52 → 7.36 | | | `bsp/app/bsp.wgsl` |
| The light grid: a pixel loops over the lights its 4 m world cell lists, not all of the frame's up to 160 (2 m cells: 0.1 ms less GPU, more than that in binning) | 7.36 → 5.08 | 8.48 → 6.26 | 114 → 157 | `bsp/app/bsp_draw.cpp`, `bsp.wgsl` |
| A light wholly in its cube's shadow is skipped before its highlight (each sum would add 0) | 5.08 → 5.02 | | | `bsp/app/bsp.wgsl` |
| The draw's pipeline made twice from one shader: a frame of v2 lit in real time with no weather takes the one compiled with only that path (`kLitOnly`, a WGSL override), so it carries no lightmap, rebake or weather code. TAKEN OUT (M75: a GPU's compiler failed on the folded copy) AND BACK as an entry point of its own (`fs_lit`), which reaches 92 of the shader's functions where the constant left all 107 in the source: Quake II's `demo1` in the modern look on the M3 Max, GPU median 9.17 → 7.66 ms a frame against the one full pipeline (the modern look's entries carry no classic look's code either) | 5.02 → 4.85 | 6.26 → 6.05 (both rows) | 157 → 163 | `bsp/app/bsp_draw.cpp`, `bsp.wgsl` |
| Two small trades, judged by eye (the first rows to change the picture): the flames' march in 14 steps, not 28 (`gpu-flames`: 32 to 100 dB, a finer grain on the `wind` shot's thin tongues in a still frame), and the parallax's in two steps a texel the ray crosses, at most as many as before (e1m1: 0.00 to 0.03% of pixels, 55 dB and up) | 4.34 → 4.04 | | | `render/flame.wgsl`, `bsp/app/bsp.wgsl` |

At 1280x720 the span went from 2.15 to 1.75 ms, but the frame stayed at 3.0 ms: the lab then
waited for every frame before the next, so its frame held the GPU's round trip (below).

The CPU's side, from the timedemo's own zones (`cpu by zone`, round 8): the world's frame is
about 0.6 ms at 720p and 0.9 ms at 1440p (it shares the memory with a busy GPU), of which Dawn's
submit is 0.26 to 0.40, the BSP's prepare 0.13 to 0.24 and the encode 0.08 to 0.13. The lab now
paces frames as the window does (one in flight), so its frame times from round 8 on are about the
GPU's round trip (0.6 ms on the M3 Max) shorter than before at the same GPU cost.

| Change (CPU) | `bsp.grid` (median ms, 720p / 1440p) | Where |
| --- | --- | --- |
| The light grid binned by runs: each row of cells along x a light's reach touches is one run from one square root, not a sphere test a cell, and the lists are the same lights in the same order (every picture the same) | 0.124 / 0.206 → 0.072 / 0.116 | `bsp/app/bsp_draw.cpp` |

Models' shadows (M54), the same demo and Mac at 2560x1440, every build run alternately with main's
(14.7 ms), found by switching each part off in a scratch build and by `se-timedemo`'s GPU time by
pass (`gpu.pass.<name>`):

| Change | GPU span (median ms) | Where |
| --- | --- | --- |
| The moving casters' 48 cube faces (8 lights) drawn as one atlas in one pass, a viewport a face, not a pass each: on the M3 Max a pass cost about 0.12 ms whatever it drew (`bsp.shadows` 3.8 to 0.09 ms at 960x540) | 22.7 → 18.1 | `bsp/app/bsp_draw.cpp`, `bsp.wgsl` |
| The blocker search reads the casters' cube alone, so a point no figure stands before skips the filter; the world's kept cube one compare again (its 4-tap soft filter cost 1.2); the capsules near a pixel found once, not for every light; the Vogel discs as constant tables turned by one spin a pixel | 18.1 → 15.7 | `bsp/app/bsp.wgsl` |

What the relief still costs at 1440p is its work: the parallax's march 0.41 ms (its steps 0.28,
the loop's presence the rest; a coarser mip for the march saves nothing), the highlights 0.26,
the texel's normal 0.10. Main had moved to 4.34 ms by the trades' row.

The quality stops (M41o), the classic pack's demo1 on the M3 Max at 2560x1440, each part priced
by `se-timedemo --price-cvars` (the demo with one thing changed, between runs with everything on,
the GPU span's median saving; about 0.05 ms is noise). What the three dearest switches spend:
the SHADOWS' 1.16 ms is the walls' kept cubes about 0.35, the moving casters' cubes 0.35 (their
soft edges nearly all of it: hard, from all eight lights, they cost 0.02) and the capsules 0.43;
the shadows in the water's mirror cost nothing measurable (0.01). The WATER's 1.0 ms is the
planar mirror's map drawn again 0.21 more than a reflection marched off the screen (0.31 more
than none; drawn at a quarter of the pixels it saves 0.05: the bill is the map's every face
again, not its pixels), the wet band 0.26, the surface's own draw 0.18 and the scene's copy
0.09; the chop 0.07, the sun's caustics and shafts 0.01 (demo1's pools are roofed), the detail
waves 0.02 and the rings' levels nothing. The SKIES' 0.5 ms is the cloud layer 0.28 and the far
land 0.10 (the cloud marched at a quarter of the pixels costs what every pixel does here).

| Change | GPU span (median ms) | Where |
| --- | --- | --- |
| The shore's wet band (a full-screen triangle a pool) scissored to the slab it can darken on the screen, and not drawn for a body with no band: every pixel the same (dm3's pools, byte for byte) | the band 0.26 → 0.14 | `render/water.cpp` |
| The mirror's fragments beyond the water's plane dropped before they are shaded, not after | both rows: the top 6.52 → 6.38 (main's run against this tree's) | `bsp/app/bsp.wgsl` |
| `r_quality medium` against the top (shadows hard-edged with no capsules, the water's reflection marched off the screen and no sun under it, the sky with no far land) | 6.38 → 5.21 (frame 6.63 → 5.49) | the stops, `shooters_edge/menu/quality.cpp` |
| `r_quality low` (no figure's shadow, a still and unreflecting pool, our sky with its mean cloud) | 6.38 → 4.67 | |
| The light shafts under water marched at a quarter of the pixels in a pass of their own (`water.shafts`, read back filtered by `water.under`), each wave read once for eight of their sixteen steps with its sine turned on from step to step (under one level surface the steps' points on it lie on a line). The shafts were 95% of `water.under`: an eye under dm3's water cost 15 ms of a 21 ms frame at 2560x1440. The same shafts, their step noise a little coarser before the resolve (`gpu-underwater`'s shafts picture 37.6 dB; the others 54 dB and over) | the shafts and the view on the software adapter 998 → 165 (the shafts 944 → 94) | `render/underwater.wgsl`, `render/underwater.cpp` |
| The figures' soft shadows searched only where a figure can be: each light with a casters' cube carries them as at most 4 cones of ways and the nearest any comes (`caster_cones`), and a pixel outside them skips the blocker search; each casters' cube face draws only the figures whose box reaches it (`box_in_face`). No pixel changes (a debug shader that painted any skipped pixel whose search would have found a blocker painted none) | dm3 at 2560x1440 on the M3 Max: the top 6.96 → 6.64; the shadows' price 1.27 → 0.96. Software adapter, demo1: the casters' cubes 17.9 → 9.3, the map's pass 38.9 → 34.0 | `bsp/app/casters.cpp`, `bsp/app/bsp.wgsl`, `bsp/app/bsp_draw.cpp` |
| The shafts under water: tops at one level count as one surface (dm3's pool is two), so they take the one-top march, and that march skips the waves its blur smooths away at all eight of a group's steps, as `caustic_at` already did. Every picture the same, byte for byte (`gpu-underwater`'s six) | software adapter, `gpu-underwater` at its size, `water.shafts` + `water.under` looking across 42.84 → 36.57 (the shafts 20.3 → 12.4), looking up 33.94 → 32.01; the M3 Max on the dm3 bots demo (the tops alone): span p95 13.12 → 12.78 | `render/underwater.cpp`, `render/underwater.wgsl` |
| The shafts under water: a wave its blur keeps whole at all eight of a group's steps (its length at least four times the widest blur, and no gust lifting its height) adds its sine at each step without the per-step weights. The Mac's limiter trace had the shafts bound by F32 arithmetic (81%), so fewer multiplies per step is the lever. Every picture the same, byte for byte (`gpu-underwater`'s six) | the M3 Max on the dm3 bots demo at 2560x1440: `water.shafts` 2.849 → 2.629 ms (−8%), `water.under` 1.231 → 1.121, span p95 13.97 → 13.58 | `render/underwater.wgsl` |
| A shadow cube's face and uv found by comparisons instead of an index into the vector (`cube_uv`), read for every lit pixel and every shadowed light: the same face and uv to the bit (`gpu-bsp`, `gpu-lights` and `shadows` keep their digests) | software adapter, `se-timedemo` demo1 at 480x270, the map's pass 34.56 → 33.14 (three runs against two) | `bsp/app/bsp.wgsl` |
| Hull 0's contents by cubes (`contents_cells`): a 16-unit grid over the world, each cube holding the one contents number every point within a unit of it falls into, found once per map in parallel (~60 ms on dm3); `point_contents` answers a point in such a cube without walking the tree. The water level's three samples in every simulated move were a third of the bots' map graph build. Same answers (a test checks random points and points either side of every axial plane; `se-load`'s match digests unchanged) | `se-load --map=dm3 --players=2 --minutes=0.01` (the load with the bots' graph), wall clock on four cores: dm3 6.5 → 3.0 s, e1m1 4.6 → 2.6 s; the graph alone 1.6 → 0.7 s on dm3 | `shooter/hull.cpp` |
| The bots' escapes from a liquid (`nav_add_escapes`) proven column by column on every thread, a batch of columns at a time, then taken in the columns' order counting the proof budget as one thread would: the same escapes, counts and links (checked on dm3, e1m1, e1m4, e1m7, e2m6, e3m6, e4m3 and start, five of them spending the whole budget) | `se-load --map=<m> --players=2 --minutes=0.01`, wall clock on four cores: dm3 3.0 → 2.0 s, e1m1 2.6 → 2.0 s | `shooterbots/escape.cpp` |
| Shooter's Edge's `r_scale`: the 3D picture drawn at a share of the window a side and upscaled by TAA-U (default 1: unchanged). A setting the player or the quality slider trades for speed, not a free win | software adapter, `se-timedemo` demo1 at 640x360, stride 4, `--price-cvars`: all on 194 ms; 0.85 saves 8.7 ms, 0.75 22.5, 0.5 43.0 (span). The Mac, dm3 bots demo at 2560x1440, stride 4: 0.85 saves 0.80 ms, 0.75 1.82 (median 4.38, p95 9.39), 0.5 3.80 (median 2.33, p95 4.49); noise 0.4 | `shooters_edge/client/world/world_draw.cpp` |

THE CODE A PIXEL DOES NOT TAKE (M124). The modern look's frame had grown to twice its time since
the round above, and no switch's price added up to it. Knocking code OUT of the faces' shader, not
switching it off, found why: with every ray off, the walks of `r_raytrace` compiled in cost Quake's
demo1 0.6 ms of `bsp`'s 5.0, and the real-time lights' path (which a rebaked frame never enters)
1.7 more. A GPU gives every pixel of a shader the registers and the stacks its longest path would
need. So a path a whole frame does not take gets a pipeline of its own: ask what an entry REACHES
(`ge shader sizes`), not what it runs.

On the M3 Max at 2560x1440 in the modern look, release build, the GPU span's median, base and
change run in turn with the Mac idle; `se-timedemo --stride=8` over Quake's demo1, Quake II's demo1
and Quake III's four.dm_66. The classic look (`r_quality 0`) is byte for byte the same on Quake's
e1m1, dm2 and dm3, Quake II's base1 and q2dm1 and Quake III's q3dm0, q3dm1 and q3dm17; the modern
look is at 45 dB under dm3's water and 60 dB and up in every other view but one at 52, with
`r_raytrace 3` too (`se-client`, `se-q3-world`).

| Frame | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| GPU span before | 12.3 ms | 16.4 ms | 8.6 ms |
| GPU span after | 7.4 ms | 7.7 ms | 5.3 ms |
| of it the map's faces (`bsp`) | 5.73 → 2.59 | 6.48 → 2.85 | 4.33 → 1.50 |
| of it the water's mirror and the other second views | 1.46 → 0.08 | 3.67 → 0.03 | |
| of it the figures' shadows (`bsp.figures`) | 1.30 → 1.17 | 1.33 → 1.05 | 0.99 → 0.72 |

| What changed | Where |
| --- | --- |
| The rays' walks are in a set of pipelines of their own (`kLooksRays`, the shader's `rays` feature), loaded when `r_raytrace` is on | `bsp/app/bsp.wgsl`, `bsp_draw_looks.cpp` |
| The faces lit by their lightmaps or the rebake are drawn by a pipeline with no real-time light in it; the few the rebake never reached (doors, lifts) by the lit one (`vs_live`) | the same |
| The faces' depth first, then their colour where it is equal, in every modern frame and in the second views (the water's mirror and up view, the room's probe, a teleporter's window), so each pixel is shaded once | `bsp_draw.cpp`, `bsp_views.cpp` |
| No mirror drawn for a pool no part of which can be on the screen: past one side of the view, or no leaf at its surface in the eye's visible set (`pool_may_show`) | `bsp_liquids.cpp` |
| The mirror, the up view and the probe read their textures with two taps and no parallax: a wave blurs more than that away | `bsp.wgsl` |
| Where a texel's four neighbours lie together in the atlas, the sampler blends them, not four loads | `bsp.wgsl` |
| The figures' shadows look only at the map's lights with a figure in the way, and ask about pools once a pixel, only when a light lies in one | `bsp.wgsl`, `bsp_draw_prepare.cpp` |

THE FACES SORTED BY THE LIGHT THAT CAN REACH THEM (M124). The same lesson a face at a time: the
moment's lights (a flash, a blast, a glowing shot) and the sky in real time were in the shader of
every face, and a face neither can reach paid for both. The cull now parts the solid faces in three
runs (`FaceClass`), each drawn by the shortest entry that lights it right. The same demos and Mac,
`--stride=24`, three runs each of base and change in turn:

| Frame (GPU span, median ms) | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| Before | 7.92 | 8.12 | 5.89 |
| After | 6.82 | 7.52 | 5.44 |
| of it the map's faces (`bsp`) | 2.52 → 1.86 | 2.83 → 2.18 | 1.74 → 1.44 |
| of it the figures' shadows (`bsp.figures`) | 0.99 → 0.82 | 0.87 → 0.77 | 0.66 → 0.54 |

| What changed | Where |
| --- | --- |
| Each solid face drawn with the moment's lights only where one reaches its box from its lit side, with the sky only where its leaf can see one by the map's visibility, else with neither | `bsp/app/face_reach.cpp`, `bsp_cull.wgsl`, `bsp.wgsl` |
| The moment's lights read off the light grid's list for the pixel's cell, each one's place tested before the whole of it is read (Quake II's demo has 10 to 32 a frame) | `bsp.wgsl` |
| The lights whose figures throw shadows in a short list of their own in the frame's uniforms, not found among all the map's lights at each pixel | `bsp.wgsl`, `bsp_draw_prepare.cpp` |

The sorting costs the CPU 0.05 to 0.15 ms a frame (`bsp.cull`), which the graphics card's time hides.

Tried and left out, for the figures' shadows: a draw a face, a draw a light, a cone's volume drawn
for each light, and a compute pass that picks the 8 x 8 tiles a shadow can fall in (it costs 0.8 ms
to find them, and the pass that draws only them is no shorter: 1.2 ms slower in Quake). The pictures:
the classic look the same byte for byte in Quake and Quake II; the modern look too, but for 0.07%
of the pixels on e1m1, a strip over a door in a room no sky can be seen from, which no longer shows
the sky's light leaking in.

NO SKY DRAWN WHERE NONE SHOWS (M124). The far land, the sky, its clouds, the veil over them and the
fix-up of the depth each cross the whole picture, in a room with no window as under the open sky.
A frame now asks whether a sky face of the eye's visible set lies within the view (`kinds_may_show`;
yes where the set is no answer: an eye in the solid), and with none leaves all five out. The same
demos and Mac, `--stride=24`, medians of three runs each of base and change in turn:

| Frame (GPU span, median ms) | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| Before | 6.97 | 7.51 | 5.35 |
| After | 6.25 | 6.23 | 5.26 |

Quake III's skies are its materials', so only the fix-up goes there. 27 modern stills (dm2, dm3, e1m1,
base1, q2dm1) and their classic pairs are the same byte for byte.

Tried and left out: both cull phases' faces in one pass over the depth already laid (no gain), and
one cull phase with no depth pyramid (0.1 ms of 6, less where a map is deep).

THE FIGURES' SHADOWS ASKED ONLY WHERE ONE CAN FALL (M124). That pass covers the screen, and each
pixel walked every light whose figures throw shadows and searched its cube. Now the CPU marks where
those shadows can lie (`bsp/app/figure_cells.hpp`): a grid of cells over the view with a bit a
light, which most pixels read as empty, then for a light that is named how near to it the nearest
figure stands along that way. A figure the map's visibility hides from a light throws no shadow of
it (over half of them in Quake's maps and base1). Medians of three runs each of base and change in
turn, `--stride=24`; then the mean of the four fixed views of `se-client --spans=100`, steady to
about 1% where a demo's median moves by 5%:

| Frame (GPU span, ms) | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| The demos, before and after | 6.23 → 5.57 | 6.22 → 5.72 | 5.15 → 5.05 |
| of it the figures' shadows (`bsp.figures`) | 0.82 → 0.43 | 0.77 → 0.30 | 0.54 → 0.20 |

| Fixed views (GPU span, mean ms) | dm2 | e1m1 | base1 | q2dm1 |
| --- | --- | --- | --- | --- |
| Before | 6.83 | 5.99 | 5.59 | 6.18 |
| After | 6.67 | 5.05 | 4.72 | 5.19 |

It costs the CPU 0.11 to 0.14 ms a frame (`bsp.figure_cells`), which a frame that waits for the graphics card
does not feel. The classic stills are the same byte for byte; so are
the modern ones, but for three of 27 whose furthest pixel is one level off. Quake III's modern
stills (q3dm1, q3dm7, q3dm17, with and without figures) are the same too.

THE FIGURES' SHADOWS AT A QUARTER OF THE PIXELS (M124). Where a shadow can fall, a pixel searches
the light's cube whether it stands in the light, in the dark or on the edge between. Now a pass at
half the size works them out at a pixel of each four, and the full pass takes the mean of the four
round it where they lie on faces turned as its own and agree within 1%; only the edges are searched
at every pixel (`fs_figures_half`, `figures_at`). The mean of the four fixed views of `se-client
--spans=100`, and the demos at `--stride=1`, medians of three runs each in turn:

| GPU span, ms | dm2 | e1m1 | base1 | q2dm1 |
| --- | --- | --- | --- | --- |
| Before | 6.65 | 5.09 | 4.75 | 5.14 |
| After | 5.99 | 5.05 | 4.10 | 4.12 |

| GPU span, ms | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Before | 5.69 | 4.96 | 3.96 |
| After | 5.60 | 4.99 | 4.03 |

It pays where figures and items stand round lamps, and does nothing for the demos, whose shadows
were already the cheap part. The modern stills differ by 53 dB or more, single pixels in a wide
shadow's soft edge; the classic look does not run it.

PLAYED WHOLE (M124). The demos at `--stride=1`, every frame drawn and timed, which alone gives a
played demo's fps: with a stride the graphics card catches up in the frames that are not timed, and
the average reads up to twice too high. One run each at 2560x1440, the tree before the first of
these cuts and the one with the figures' shadows:

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Average fps | 71 → 134 | 63 → 153 | 111 → 177 |
| Median frame, ms | 13.6 → 6.9 | 16.2 → 6.1 | 8.7 → 5.3 |
| GPU span, median ms | 12.5 → 5.7 | 15.2 → 5.1 | 7.5 → 4.0 |

THE SOLID FACES BY A SHADER OF THEIR OWN (M124). The modern look's faces were all drawn by a shader
that knew every kind: the sky, liquids and teleporters, the fog and the polished materials' finish,
whose code costs a wall it never runs on. The solid faces, nearly all of the picture, now have sets
of their own (`bsp.wgsl`'s `solid`), with no other kind's code, no fog's in a frame with none
(`Options::clear_air`) and no finish's in a map with none (`dull`); the water's mirror draws its
walls by them too. Medians of three runs each in turn at 2560x1440, the means of `se-client
--spans=100`'s four views and the demos at `--stride=1`:

| GPU span, ms | dm2 | dm3 | e1m1 | base1 | q2dm1 |
| --- | --- | --- | --- | --- | --- |
| Before | 6.10 | 3.71 | 5.15 | 4.15 | 4.15 |
| After | 5.51 | 3.14 | 4.73 | 3.49 | 3.60 |

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| GPU span, median ms | 5.61 → 5.27 | 5.06 → 4.66 | 4.03 → 3.73 |
| Average fps | 136 → 144 | 153 → 165 | 175 → 184 |

84 stills over eight maps of the three games, both looks and one map in thick fog, are the same bit
for bit. A map's load takes as long as before, with the driver's shader cache empty or full. dm2
stays on the fog's set: the haze over its liquids is in reach nearly everywhere.

A MOVING LIGHT'S SHADOW CUBE IN ONE PASS, OF WHAT IT REACHES (M124). A lamp's cube is drawn once and
kept, but a rocket's, a blast's or a flash's is drawn again every frame, about two of them a frame
in all three demos, and each was six passes of the whole map (13 to 24 thousand triangles a side).
A side now draws only the faces whose box its light's reach comes to (`cube_faces.hpp`, runs of the
index buffer chosen on the CPU in a few microseconds), and a cube is one layer with its six sides as
tiles, so one pass. Faces alone won about 1 %; the passes were the cost, on the GPU and in the
driver's submit alike. Medians of three runs each in turn at 2560x1440, `--stride=1`:

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Median frame, ms | 6.40 → 6.25 | 5.73 → 5.55 | 5.12 → 4.78 |
| Submit, median ms | 1.38 → 1.15 | 0.67 → 0.58 | 0.71 → 0.60 |
| Average fps | 144 → 148 | 164 → 166 | 183 → 193 |

The stills of dm2, e1m1, base1 and q2dm1 in both looks and of q3dm1, q3dm7 and q3dm17 in the classic
look are the same bit for bit; Quake III's modern stills differ by one or two steps of 255 in a few
pixels (a tile's place is a third of its layer's width, which no float holds exactly).

THE RELIEF, THE SKY OVER A SPECK, AND THE MOTION (M124). Three small cuts of the modern look's frame.
The relief's march (`parallax` in `bsp.wgsl`) worked out its texture's place in the atlas and four
clamped texels at each of its up to 14 steps; it works the place out once and takes one filtered
read a step. Each puff and speck asks whether the sky is over it by a march up the map
(`bsp::march`), which walked down the tree from its root at every step; it now starts from the
first node whose answer may have changed. And the motion target is stored only when something reads
it (an upscale, or made frames), not on every modern frame. Medians of three runs each in turn at
2560x1440, `--stride=1` (Quake III's walls have no relief, and its gain is within the noise):

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Median frame, ms | 6.25 → 6.15 | 5.54 → 5.43 | 4.71 → 4.72 |
| GPU span, median ms | 5.22 → 5.07 | 4.68 → 4.51 | 3.65 → 3.61 |
| Average fps | 147 → 150 | 166 → 170 | 195 → 195 |

The classic look's stills are the same bit for bit, and so are Quake III's; the modern look's differ
in at most 0.06 % of their pixels (57 dB or more), along the relief's edges. TRIED AND LEFT OUT: the
scene kept for the reflections (`mirror.keep`, 0.16 to 0.20 ms) left out while no smooth floor and
no wet blood is on screen: one is in 89 to 100 % of the demos' frames.

ONE ROUND FOR THE WALLS (M124). The modern look drew the map in two rounds round a depth pyramid: the
faces last frame's pyramid did not hide, a new pyramid off their depth, a second cull, and what that
showed after all. That is six passes for a set the map's own visibility has already thinned, and
since the faces' depth is drawn before they are shaded, a face behind another costs its triangles
alone. The pyramid, the second cull and the second draws are gone (0.37 ms of passes for 0.05 to 0.09
of more depth drawn), and the cull's three dispatches share a pass. The figures' own pass stores each
pixel's view depth and normal, 8 bytes in place of its point's 16, and works the point out from the
pixel's ray. Medians of three runs each in turn at 2560x1440, `--stride=1`:

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Median frame, ms | 6.08 → 5.91 | 5.41 → 5.25 | 4.69 → 4.52 |
| GPU span, median ms | 5.11 → 4.87 | 4.49 → 4.28 | 3.60 → 3.42 |
| Average fps | 151 → 156 | 171 → 177 | 196 → 202 |

On the largest map tried (a 29 MB QuakeWorld hub of open halls) six fixed views' GPU spans fall from
7.5, 5.1, 5.9, 6.3, 6.7 and 9.8 ms to 7.1, 4.4, 5.4, 5.6, 6.3 and 9.4 (`se-client --spans=120`). The
stills of e1m1, dm2, base1, q3dm17 and q3dm7 are the same in both looks (two views of twelve differ
by 91 dB or more), q2dm1's classic ones bit for bit and its modern ones in at most 0.06 % of their
pixels. TRIED AND LEFT OUT: the figures' passes cut to the part of the screen their shadows can
reach, which is 79 to 98 % of it.

THE CPU'S HALF (M124). Found with macOS's `sample` over `se-timedemo --look=modern --size=480,270`,
where the frame waits on the CPU; the pictures differ by no more than two runs of one build do. At
2560x1440 on the M3 Max, `--stride=24`, two runs each of base and change in turn (the lab's
`cpu by zone`, medians):

| Frame | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| The world's CPU time, ms | 1.21 → 1.13 | 2.20 → 1.90 | 2.76 → 2.57 |
| of it the map's prepare (`world.bsp`) | 0.24 → 0.23 | 0.71 → 0.50 | 0.79 → 0.57 |

| What changed | Where |
| --- | --- |
| A light's casters merged into its four cones by each cone's best partner, kept between merges, not by asking every pair again each time: up to 77 bodies and pieces a light in Quake II's demo, a third of its CPU frame at a small size. The same cones to the bit (both ways run side by side over 2000 lights in Quake II's demo and 2000 in Quake III's) | `bsp/app/casters.cpp` |
| A figure far from a light's way to a model passed over by its sphere before its capsule is worked out (`well_clear`) | `shooters_edge/app/effects.cpp` |
| A march through the map (is the sky open over this smoke) steps over what cannot leave the leaf it is in | `bsp/survey.cpp` |

A second pass over the same half, medians of three runs each in turn at 480x270, `--stride=1`:

| Demo | Quake `demo1` | Quake II `demo1` | Quake III `four` |
| --- | --- | --- | --- |
| Average fps | 565 → 563 | 435 → 480 | 438 → 480 |
| Median frame, ms | 1.59 → 1.63 | 2.24 → 1.97 | 2.31 → 2.01 |
| The world's CPU time, ms | 1.00 → 1.01 | 1.70 → 1.38 | 1.38 → 1.22 |
| The things placed (`placed`), ms | 0.05 → 0.05 | 0.10 → 0.10 | 0.48 → 0.25 |

Quake's frame waits on the GPU even there, so it is unchanged. The stills of e1m1, dm2, base1, q2dm1,
q3dm17 and q3dm7 are the same in both looks.

| What changed | Where |
| --- | --- |
| The dust of a figure arriving: when a flake lands is a search of 30 halvings, asked of all 1400 each frame. A table of the landing at 257 even shares leaves out the flakes that cannot set off in this frame, and the search is asked of the rest | `shooters_edge/app/effects.cpp` (`Landing`) |
| Which figures may stand between a light and a model tested 32 at once as balls in floats (`FigureRounds`), before any is looked at closely | `shooters_edge/app/effects.cpp` |
| What the map says of a pool's surface (its leaves' clusters, which parts are over liquid) kept from frame to frame. Choosing the pool to mirror read every leaf of the map for each pool, 11 % of Quake II's frame | `bsp/app/bsp_liquids.cpp` (`PoolSurface`) |
| Two cones' union asked its arc cosine only where their chord does not already say it is wider than the best found | `bsp/app/casters.cpp` (`surely_wider`) |
| The lights of the moment against the walls: 32 faces' boxes at once, the plane asked of those near | `bsp/app/bsp_cull.cpp` (`near_light`) |
| A figure's shadow triangles written in place, each of a Quake III mesh's points turned once and not once a corner | `shooters_edge/client/world/world_models_place.cpp`, `world_materials.cpp` |

### The colour of fire

`render::blackbody` integrates Planck's law over 401 wavelengths, and every flame and live blast
asked for it anew each frame: about 29% of the main thread's time in Quake III's four on the M3 Max
(`se-timedemo --look=modern --size=480,270`, sampled). The same bits come back (compared over 8,000
temperatures from 150 to 45,000 K; the container's release build, one call):

| Change | One temperature | Where |
| --- | --- | --- |
| What a wavelength gives whatever the temperature worked out once (the observer's weights, Planck's scale) | 35.7 → 5.8 µs | `render/blackbody.cpp` |
| The last eight temperatures' answers kept: torches share one, and a blast's colour and candela ask for the same | 5.8 → 0.01 µs when it is among them | `render/blackbody.cpp` |
| A flame's waver worked out without its light's colour | 35.7 µs a flame drawn → none | `render/flame.cpp` |
| A cooling light (a blast's, a muzzle flash's) read between two kept temperatures 8 K apart (`heat_light`; within two thousandths, held by a test) | 5.9 → 0.02 µs (0.07 while the temperatures are first met) | `render/explosion.cpp`, `render/muzzle.cpp` |

Together on the M3 Max (Quake III's `four`, the modern look, three runs each way): the median CPU
frame 4.15 → 2.55 ms at 480x270, `world.extras` 0.88 → 0.02 ms. At 2560x1440 with every frame played
it stays at about 167 frames a second: the GPU is the limit there.

THE MAP'S VISIBILITY WITH LIQUIDS SEEN THROUGH, AND ONE PASS FOR WHAT WRITES NO DEPTH (M124). With any
liquid drawn see-through the map's own visibility was put aside and every face went to the cull:
4293 of 4295 on q3dm17, for its teleporters' glow, and 4318 of 5176 in Quake's demo1, whose maps set
their own `wateralpha`. The reason holds only where the visibility was worked out with the liquids
solid, so it is now kept in a map of version 46, and in the older ones put aside only in a frame with a
see-through liquid's face in view (`kinds_may_show`, `bsp/app/bsp_cull.hpp`). The same question
leaves out "bsp.liquids" where no such face is in view. Then the flames, the specks, the blasts, the
beams' ribbons and the blended sprites, a pass each, are drawn in one (`render::OverPass`, "over"); the
flames keep their own before the liquids where one is on screen, and the sprites theirs where hot air
bends the picture. The demos at 2560x1440, `--stride=1`, M3 Max, medians of two runs in turn:

| fps (GPU span, median ms) | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| Before | 157 (5.73) | 179 | 218.5 (4.31) |
| After | 170 (5.39) | 180 | 226 (4.15) |

Quake II's maps had no such liquid in the demo. Stills of 17 maps in both looks are the same bit for
bit but for three views: one pixel on a seam (dm3, water half clear), a few on q3dm0, and a slot on
q3dm11 where a slime standing upright in a wall is not drawn by the modern look, so what shows behind
it is another part of the void.

THE REFLECTIONS' PICTURE AT HALF SIZE (M124). The scene kept for the next frame's reflections was
copied whole in every frame. The games now keep half its width and height (`render::MirrorKeep`,
`mirror_size` in `client/world/world_draw.cpp`), and all of it only under r_raytrace 2, whose polished floors
are mirrors one looks into. The demos at 2560x1440, `--stride=1`, the demo's clock, M3 Max, medians of
three runs in turn:

| fps | Quake | Quake II demo1 | demo2 | Quake III |
| --- | --- | --- | --- | --- |
| Before | 189.1 | 214.8 | 186.8 | 263.6 |
| After | 190.7 | 216.7 | 187.5 | 265.3 |

Pools of blood seen from the side, from above and level (`se-blood` on dm3 and e1m1, 1920x1080) keep
60 dB and more against the whole picture, at most 0.04% of a frame's pixels changed, all on the edges
in the pool. The smoothest floors of Quake's and Quake II's maps, at the defaults and at r_quality 10,
are within one step of 255 (six with `r_reflections_strength 1`), and still water, which has a mirror
of its own, and 43 views of six Quake III maps are the same bit for bit.

Then a floor's pixel whose share of the room is under a two-thousandth (looked down on, its Fresnel is
4%, its gloss a twentieth and the strength a tenth) marches nothing (`kFaintShare` in
`bsp/app/bsp.wgsl`): Quake 191.1 to 192.0 fps, Quake II 216.3 to 218.4, demo2 187.7 to 187.6, Quake
III 265.5 to 266.3, the smoothest floors still within one step of 255.

Tried beside it and left out, since none paid:

- Keeping no picture where nothing in view reflects: a smooth floor or wet blood is in view in every
  frame of the Quake and Quake II demos and in nine of ten of Quake III's.
- The whole picture for wet blood in view and half elsewhere: blood is in view so often that the gain
  went, and the half cannot be told from it.
- The figures' shadow passes drawn only over the screen tiles their cells cover: the cells cover 77 to
  100% of the screen.
- The figures' shadows without their water's code in the frames whose lights near a pool have no caster:
  192.5 to 192.6 fps in Quake's demo1 over eight runs.
- The time between the GPU's passes (0.36 ms a frame in a Metal trace of Quake's demo1): half of it is
  the benchmark waiting for one frame before it hands over the next, the rest the uploads. No pass of
  ours waits.

## Shooter's Edge's start and map loads

Measured on the M3 Max (Metal), release build, the remastered packs with their enhanced cache, a
960x540 window (1920x1080 pixels): the window's timeline (its status lines stamped as they came),
macOS's `sample <pid>` over the start, and the exit line's longest frame. The pictures are
unchanged (a settled frame of dm3 byte for byte the size of main's).

| Change | No frame drawn at start | A map's load on the window's thread | Longest frame while a map loads | Where |
| --- | --- | --- | --- | --- |
| The pack's SHA-256 kept per pack (`find_cache` hashed the 179 MB pack every call: three times a world, again for the pictures and the enhance run) | | 1.25 s less | | `shooters_edge/classic/enhance/cached.cpp` |
| The world's CPU half (`read_world`: the textures' and skins' PNGs, the rebake, the probes) on a thread, its pipelines polled (`PipelineSet::ready`) while frames go on, the window opened first on the title, the first pictures read on a thread and the enhance run's pack opened on its own | about 12 s → 0.6 s (the window's first frame), the menu up at 1.9 s | about 3.3 s → 0.22 s (`begin_world`'s uploads) | 3.3 s → 0.22 to 0.26 s (start: drawn 3.7 s after it was asked for; dm6: 2.1 s) | `client/content/map_load.hpp`, `world_draw.hpp`, `gpu/pipeline.hpp`, `enhance/progress.hpp` |
| An enhance run that wrote nothing no longer makes the world again | about 5 s less | | | `client/window/main.cpp` |
| The world's GPU half made in steps, one a frame (the frame's passes; the effects, the weapon and the 2D layer; the map; its models; the extras' three parts), each 5 to 25 ms; the other worlds' moon maps decoded and their mips worked once a process (115 ms every world's sky before); a shader module kept a device by its WGSL; the classic grade's palette search on the read's thread | | | 0.22 s → about 50 ms (dm6, start), the frame the new world is first drawn (its shadow cubes, all at once, as the renderer's first frame of a map does) | `client/world/world_draw.cpp`, `world_extras.hpp`, `render/moon_maps.cpp`, `gpu/pipeline.hpp` |
| A new map's world warmed up offscreen before it is shown: a frame at a time, from where the player will stand, nothing drawn but the sky's tables and two new shadow cubes (a cube is the map drawn six times, about 6 ms of GPU on dm6; the first frame shown used to draw all 32 at once, a 60 ms GPU frame); the title's clouds at a quarter of the pixels spread over four frames (its GPU frame about 20–26 ms → 15) | | | about 50 ms → 27 to 36 ms (dm6, start; the title at start), at most one refresh missed | `client/content/map_load.hpp`, `world_draw.hpp`'s `warm_world`, `bsp/app/bsp_draw.hpp`'s `first_all`, `encode_bsp_shadows` |

Before, the start drew nothing for about 12 s: the first world made before the window opened
(3.3 s: 1.65 s waiting on Dawn's pipeline compiles, 1.3 s of PNG decode, the rest hashing), the
pictures and the enhance run's start (0.8 s and 0.95 s, both hashing the pack), then the same
world made again when the background run ended with every stage up to date.

**The models' upload.** `create_morph` wrote every frame's vertices, then the 4096-texel-wide skin
atlas a texel at a time, on one thread: 20.8 of Quake demo1's 162 ms load on the M3 Max. Each part's
place is now known first (`pack_morph_models`), so frames and skins are written side by side; a
normal's rounding calls no library function, and the atlas's empty texels are never written. The
bytes are the same (a test, with one worker and with eight). 1.6 million vertices and 90 skins in the
container's four threads: 37–67 → 11–13 ms, 23–37 ms on one thread.

## Shooter's Edge's server frame

Measured with `build/release/labs se-load --basedir=<the full game> --map=dm3
--players=2,4,8,16 --servers=2 --minutes=0.5`: bots as classic-protocol clients over the simulated
network, the server's own frame on the wall clock (the container, release build). Every server's
digest held.

| Change | 2 players | 4 | 8 | 16 (mean us) | 16-player servers a core | Where |
| --- | --- | --- | --- | --- | --- | --- |
| A point's cluster remembered by its exact bits (the vis hook walked the map's tree for both points of every client-and-entity pair, nine points for a door's box) | 150 → 41 | 268 → 74 | 600 → 140 | 1316 → 318 | 10 → 41 | `games/shooters_edge/server/bsp_map.cpp` |

## Shooter's Edge's bots' thinking

Measured with `build/release/labs se-load --basedir=<the full game> --game=id1 --map=dm3
--players=16 --servers=1 --minutes=2`: "bots a frame us", every client's tick with the bot
thinking in it, three runs of each build interleaved on the container (release build). The match's
digest (046dfeb9959ec726) held.

| Change | 16 bots a frame (us, three runs) | Where |
| --- | --- | --- |
| The fastest link kept per graph (every route scanned every link, a root each, for its heuristic's speed: a mate's run to an item, `route_s`, routed several times a think) | 1925, 1918, 1888 → 1679, 1682, 1687 (−12%) | `kits/shooterbots/nav.cpp` `nav_fastest` |

## The scene copied under a liquid

The water reads the frame behind it from a copy of the whole screen's colour and depth, made when a
body's box met the frustum. Behind walls, mostly: an occlusion query over the "water" pass counted
some of it visible in 22 of the 109 frames of Quake's demo1 that copied, and in 4 of 43 of Quake
II's. The boxes round what reads the copy are now drawn against the frame's own depth first, and one
visible pixel dispatches the copy (`render/scene_copy.hpp`); the lava's and the slime's copy the
same. The pictures are the same to the byte (three stills of each demo, the water and liquid labs'
digests).

On the M3 Max at 2560x1440 (whole demos, medians of four runs in swapped order, before / after):

| Demo | `r_quality` | Average fps | `water.copy`, mean over all frames | `liquid.copy` |
| --- | --- | --- | --- | --- |
| Quake demo1 | 5 | 299.1 / 301.6 | 0.107 / 0.082 ms | |
| Quake demo1 | 10 | 261.2 / 262.5 | 0.123 / 0.108 ms | |
| Quake II demo1 | 5 | 280.8 / 283.6 | 0.054 / 0.021 ms | |
| Quake II demo1 | 10 | 244.4 / 245.7 | 0.063 / 0.034 ms | |
| Quake II demo2 | 5 | 270.1 / 272.0 | 0.050 / 0.047 ms | 0.112 / 0.108 ms |
| Quake II demo2 | 10 | 240.4 / 240.2 | 0.062 / 0.037 ms | 0.117 / 0.107 ms |

The slowest 1 % is the same within its spread. The copy itself is 0.13 to 0.16 ms where it runs.

Two draws over a body's box test no depth: the air over lava and slime, and the light a pool throws
on its room. Behind a wall they shaded every pixel their box covered and dropped it. The same test
now gives each box's own indirect draw its instance (`draw_shown`).

**Tried and slower: a fragment stage that stores "seen".** The boxes' pixels first wrote the copy's
group count into a buffer themselves. On the M3 Max the usual frame's copy fell to 0.03 ms, and the
frames where water filled the view paid 3 to 7 ms for the test: Quake's demo1 at `r_quality 10` went
from 226 to 215 fps, its slowest 1 % from 77 to 67. An occlusion query a box counts the same pixels
in the depth test's own hardware, and a compute pass turns the counts into the group count.

**While it shows, no test.** The queries still doubled the copy in the frames that show water (0.15
to 0.3 ms), so the answer is read back and a box that has shown is taken to show for 15 frames. And
the pass runs once on nothing among a level's first frames: its first run took 4 to 6 ms of the
processor, which had fallen on the first sight of water.

## The small full-screen passes

At 2560x1440 the passes round the world's draw took about 3.6 ms of a 6 ms GPU frame. Four things
in them did work the picture never showed:

- **Passes with nothing to draw.** The explosions, the particles, the beams, the bolts and the held
  weapon each opened a render pass whether or not anything was staged. On a GPU that draws in
  tiles, a pass loads its targets from memory and stores them back: colour at 8 bytes a pixel and
  depth at 4, each way, is about 88 MB of traffic at that size for no picture. They now end as an
  empty compute pass under their own name (`FrameRecorder::idle`), so the stats keep the row.
- **The fire laid over the picture** (`explosions.up`) covered one rectangle round every staged
  ball: two blasts in opposite corners laid the whole screen. It is now a rectangle a ball, those
  that overlap grown into one (`add_rect`), so no pixel is blended twice.
- **Texel reads.** `explosions.up` read 16 depths a pixel one at a time, and `ao.apply` four
  texels; both now gather four at a time (4 reads and 2). The gathered values are the ones the
  single reads gave.

- **The post pass's passing effects.** A teleporter's arrival (24 reads), the ripple under water,
  the smaller view and the edge blend are each off by a uniform in nearly every frame, and their code
  was in the pipeline every pixel ran. The pass is now built twice, without them and with, and
  `Post::passing` picks: a frame that has none of them draws without their code.
- **The water's foam, rain and splashes.** A pool's pixels carried the whitecaps' trail (ten looks
  back over every wave), the lace, the churn, the rain's ten layers of rings and the wakes summed ring
  by ring, each off by a uniform. `Water::Slot::quiet` picks the pipeline without them; the wakes' map
  is still read. A pixel too far for the stir's ripples no longer works them out.
- **The rings after a fight in the water.** The wakes' map was one body's a frame; every other body
  with rings summed them at each vertex and pixel, and a map may split one pool into two bodies. Each
  body with rings on the screen has a map of its own now (four at most, `render/water_wakes.hpp`),
  written only over its own box, so two halves of a pool cost what the whole does. The churn where a
  body went in looped over every ring at each pixel: the few still churning come first and it stops
  after them, and a pool with nothing white but that is drawn without the foam's and the rain's code
  (the churn itself was taken out later). Quake's demo1 at 960x540 on the container's software adapter: the water and
  its maps 13.5 to 11.4 ms a frame. On an M3 Max at 2560x1440: 193 to 206 fps, the 1% low 55 to 112,
  the maps' bake 0.1 ms at its dearest. A map keeps no ripple under two of its texels (2, 8 and
  32 cm by distance); what it drops roughens the water, on every body alike.
- **The air round a flame.** Most of a flame's bounding sphere is empty, and each of a ray's 14 steps
  there drew the spine's sway (four hashes) before it was told so; the sway's widest is now tested
  first.
- **The smoke of a blast that fills the view.** Every pixel of a ball worked out the sun and the sky
  on it, the eye's exposure and the fire's light at its heart, one answer for the whole ball, and
  every pixel of a puff or a speck its heat's light and the sky's: the vertices do it now, once a
  quad. Each step in the smoke read the billows twice more toward the sun even in a closed room,
  where no sun comes in, and looked up the light of fire that had gone out: both are left out. On the
  container's software adapter at 960x540, a ball near the eye in a closed room took 69 to 49 ms at
  half a second and 68 to 49 ms at one and a half (the frame less the same frame without it); in the
  open, about the same as before.
- **The air over lava and slime.** `liquid.air` was a pass of its own over the surfaces' three
  targets, opened even with no air to draw; it draws on in the `liquid` pass now, whose time holds
  both.
- **The fog's froxels out of the sun.** Each asked how far the medium runs toward the sun and straight
  up (six steps each, over every volume) and read the cloud over it, in a closed room too. The key
  light's shadow is now looked up first: where it is none, only a volume with a share of the sky's
  light still looks up.

- **The bloom's tent.** Bringing a level up took nine bilinear reads a texel; the same sum is four,
  two an axis, each pair of texels read between them by their weights. On an M3 Max at 2560x1440:
  0.202 to 0.195 ms in Quake's demo1, 0.209 to 0.198 in Quake III's four. Tried and left out: the
  downsample's 13 reads shared across a workgroup (2.8 a texel through workgroup memory and a
  barrier), 0.04 ms slower there.
- **The cloud's shadow in the air, near only.** `sky.shafts` walked each of 128 x 72 rays 20 km out
  in every frame, though most views of a walled level show no sky and nothing past a few hundred
  metres. A game that knows so says how far its air is read (`FrameView::air_reach_m`): at 488 m or
  less 5 of the 32 slices are walked, and the picture is the same bit for bit. With every frame so,
  on the same Mac: 0.149 to 0.028 ms and 245 to 252 fps in Quake's demo1, 0.205 to 0.033 and 251 to
  260 in Quake III's four (medians of four runs).
- **The clouds' domes while no sky shows.** The first frame with sky in it baked the clouds' noise and
  marched every dome whole, and so did each frame the sky came back in after 3 s: Quake's demo1 at
  r_quality 10 on the same Mac holds one frame for 50 ms, and its 1% low is 64 fps, 114 with no
  cloud. The key that
  stands now serves for a minute and fades to the next one, marched a slice a frame;
  `encode_clouds_ahead` makes the first in the frames before the sky comes. Kept alone, the sky's
  return took 17.3 to 9.6 ms; the first sight waits for the games' call.
- **The water as one simulated sheet** (M128, `docs/water.md` § The living sheet), which replaced the
  waves summed by every pixel and the wakes' maps above. On an M3 Max at 2560x1440, the median GPU
  time of a frame, two runs each: Quake's e1m2 at `r_quality` 10 from 7.80 to 7.62 ms and 7.69 to
  7.46, dm3 at 10 the same at the water's edge (5.93, 5.92) and 7.58 to 7.47 under it, e1m2 at 5 from
  4.92 to 5.03 and 5.70 to 5.64, and the recording demo2 at 10 from 4.87 to 5.00 (169.3 to 166.6 fps).
  A pixel costs less and the frame carries a simulation, so a view full of water gains and a run with
  little of it in sight loses about 2 %. The step's cost does not show under its own name: that GPU
  runs it beside `ao.apply` or the world's pass, which read slower for it.

The same pictures: the post, explosion, muzzle, beam, bolt, particle, view-model and occlusion tests pass
unchanged. The time is a hardware GPU's to show: `gpustats` on the Mac, before and after.

## Weapon effects and flames

Measured on the software adapter (Mesa's lavapipe) in the 4-core Linux x86-64 container, the median
of repeated runs of each build one after the other. Compare the columns, not the milliseconds: a GPU
is far faster, and it gains the same share of the work.

| Change | Before | After | Where |
| --- | --- | --- | --- |
| Explosions marched one ray a 2 x 2 block at every common size, the depth each ray stopped at kept for the laying over (24 blasts over each other at 960 x 540, less the empty frame) | young 211 ms, mid 283, old 272 | young 57 ms, mid 82, old 88 | `explosions.wgsl`, `explosions_up.wgsl` |
| Flames as one skin met in closed form in place of a march through a volume (640 wide) | a torch close by 4.4 ms, a campfire 3.9, a hall of them 0.60 | 2.2 ms, 3.1, 0.23 | `flame.wgsl` |
| The lightning bolt's channel crinkled per pixel | 0.121 ms | 0.097 ms | `beams.wgsl` |

Hits, trails, energy balls, spent cases and blasts under water are records written once and aged by
the shader: their CPU cost is a copy of 64 to 160 bytes as they happen (a spent case's whole flight is
solved at the throw, about 1.5 us) and nothing on the frames after.

## Quake III Arena's compiled modules

Every Quake III game, client game and menu module runs on the compiled-module VM
(`kits/quakec/qvm.cpp`). Measured with a standalone -O2 driver around `load_qvm` and `qvm_call`
(the VM's sample `fib(27)` twenty times; the game's own `cgame.qvm` and `qagame.qvm` called with a
host that answers every system call 0), the best of six runs of each build interleaved, in the
4-core Linux x86-64 container. Every call's result, instruction count, system calls and fault
were the same in both builds; the VM's tests and the Quake III labs' digests held.

| Change | fib 27 x 20 | cgame | qagame | Where |
| --- | --- | --- | --- | --- |
| The handlers threaded: each ends by jumping through a table of the handlers' addresses (GCC's and Clang's labels as values; the switch stays elsewhere). Under valgrind's branch model the indirect jumps mispredicted 33% less and 7% fewer instructions ran | 457 → 412 ms (−10%) | | | `kits/quakec/qvm.cpp` |
| Four common pairs fused at load (LOCAL LOAD4 is 14% of the modules' neighbours, then CONST LOAD4, CONST ADD, CONST JUMP), each instruction still counted and its fault placed at its own index; the constant load's and the constant jump's checks proven by the loader instead of run each time | | | | `kits/quakec/qvm.cpp` |
| Both, together | 457 → 329 ms (−28%) | 11.0 → 7.9 ms (−28%) | 3.4 → 2.4 ms (−29%) | |

## Quake III Arena's timedemo and map load

`labs se-timedemo --basedir=<q3> --game=baseq3 --demo=demos/four.dm_66 --size=480,270
--look=classic` on a release build of the one game (`SE_GAMES=q3`), in the 4-core Linux container
on Mesa's lavapipe: the game's own `four` demo played as fast as it draws (`fps.*`), and the map's
load in two steps (`load.map`, the file read; `load.world`, the world's read and its GPU build).
The original game's own timedemo of the same demo, at the same size on the same machine (its
renderer on Mesa's llvmpipe), plays it at 259 fps; ours draws it at 180 to 190 fps. The digest
(636dfb1466c0f9f8) held through every row.

| Change | load.world | Where |
| --- | --- | --- |
| The enhance cache's packs hashed only when a cache folder holds an enhanced stage, and then in parallel; the far land's mesh built at its first draw in the classic look, which never draws it | 6.0 → 3.4-3.8 s | `classic/enhance/cached.cpp`, `client/world_draw*.cpp` |
| The game folder's listings taken once for the world's read (`HoldFolderListings`): its 1,040 lookups of pictures the folder does not hold each listed the network-mounted folder | 3.80 → 3.62 s (−5%) | `classic/content/files.cpp`, `client/world/world_draw_read.cpp` |
| The GPU's pipelines compiled on every hardware thread, not Dawn's default two: the engine hands Dawn its own platform (`gpu/dawn_platform.hpp`), whose worker pool is as wide as the machine | 3.57 → 3.0-3.2 s | `engine/gpu/dawn_platform.cpp`, `device.cpp` |
| What the GPU's compilers made of each pipeline kept on disk (`gpu/pipeline_cache.hpp`: Dawn's blobs by key, `GE_GPU_CACHE`, 512 MiB cap), so a map loaded again, in this run or the next, builds its pipelines from the cache | cold 3.0-3.2 → warm 2.7-2.9 s | `engine/gpu/pipeline_cache.cpp` |
| The renderer's CPU tables (the clouds' noise and billows, 0.17 s; the decals' atlas, 0.11 s) begun on a thread of their own by `render::start_bakes` when a game opens its window, so the map's load finds them made; each is a function-local static, so a caller that comes early waits for that one and the bytes are the same either way (`render_bakes_test`) | 0.28 s off the load's thread (release, four cores); the game calls it from its start | `engine/render/bakes.cpp` |
| The sky's star cells and moon maps (the `sky.stars_moon` zone, 130-150 ms at every load in the modern look) worked once a process instead of at every load, and begun early on the bake thread (`star_texture_bytes`, `prepare_moon_maps`); the moon face's mips kept for its generation. A load then only uploads them; the bytes are the same code's (`render_bakes_test`) | a later load's stars 105 → 1-4 ms, moon face 31 → 1-3 ms (debug, ASan, `create_star_texture` and `create_moon_texture` timed three times in one process); the first load's moon maps off its thread | `engine/render/stars.cpp`, `moon.cpp`, `moon_maps.cpp`, `bakes.cpp` |
| The far land's horizons: the bearings' sines once, and a step whose slope is clearly under the best one skips its arc tangent (the mesh's bytes unchanged: every kind at two sites hashed before and after, `far-land`'s digest held) | 15.6 → 14.0 s for every kind's mesh twice, 10% | `engine/render/far_land.cpp` |
| The load path's CPU: the cloud's two noise volumes built in slices on the bake pool (673 → 180 ms, the same bytes), the pk3's inflate decoding by a 9-bit table instead of bit by bit, CRC-32 by slicing-by-8, and the lab's allocation counters in 16 shards instead of three shared atomics | warm 2.7-2.9 → 2.0-2.5 s, cold 2.7-3.2 s; `load.map` 95 → 46 ms | `engine/render/clouds.cpp`, `engine/core/inflate.cpp`, `engine/prof/memory.cpp` |
| A map read for the classic look (its materials' picture is the whole frame) makes none of the modern frame's pipelines, targets or extras: the sky, its clouds, the post pass, bloom, TAA, the effects, the liquids and flames | 3.7 → 1.15 s (−69%; measured before the three rows above) | `client/world/world_draw_build.cpp` (`WorldDraw::pictured`) |
| The modern look's far land built on a thread of its own beside the rest of the load, and taken when the world is made (`WorldDraw::far_build`) | Quake `demo1` on the M3 Max at `r_quality 5`: 1.49 → 1.29 s (`load.read.sky` 281 → 66 ms) | `client/world/world_draw_read.cpp`, `world_draw_build.cpp` |
| The enhanced cache's pictures unpacked side by side: a map's textures each a band of the bake pool (`TextureSource` is asked from several threads), the models' skins on threads of their own (the far land holds the pool then); and a skin's place in the atlas settled by the sizes alone, so each is redrawn once | Quake `demo1` with an enhanced cache at `r_quality 5`, container: `load.read` 3.2-3.8 → 1.1-1.2 s with the row above (textures 0.77-0.91 → 0.30-0.36 s, models 1.40-1.52 → 0.69-0.76 s), `load.world` 5.6-6.6 → 4.0-4.6 s | `bsp/app/draw_data_atlas.cpp`, `client/world/world_models_read.cpp` |
| A match's figures (their models, skins and animation tables) opened on threads of their own while the items and the weapons are read; a figure more costs the read little | `four` with its players, container: the figures' part of the read 54-61 → 29 ms, `load.read.sky` 178-185 → 161-170 | `games/q3/client/q3_things_lights.cpp` |
| Memory: the pixels only the GPU reads (the relief, the cover, the palette indices, the sky box, a 46 map's pictures) freed once the world's draw is made (`free_uploaded`); the textures and lightmaps stay for the streamed pages and the map from above | Quake `demo1` with an enhanced cache: 49 MB less held; `four`: 27 MB | `bsp/app/draw_data.cpp`, `client/world/world_draw_build.cpp`, `world_materials.cpp` |

A frame of the same demo (`four` at `r_quality 1`, 480x270, container, means over the run, before
and after on a quiet machine):

| What changed | Before → after | Where |
| --- | --- | --- |
| A torn piece's limp body holds its own bones, points and joints alone (`part_of`). It kept the whole body's, so every piece swept and solved a full figure at every step | `world.gore.step` 0.64 → 0.16 ms, `world.gore` 0.85 → 0.35, `world` 3.9-4.0 → 3.2-3.6; the run's digest unchanged | `client/ragdoll_gore.cpp` |
| A torn piece is drawn as its own part of the body's mesh (`MeshList::append_solid`). Each piece was the whole figure with every other part folded to a point, all of it lit, copied and uploaded again every frame | `world` mean 3.79-3.92 → 3.47-3.56 ms, `world.bsp` 2.16-2.21 → 1.90-1.95, `world.gore` 0.38-0.40 → 0.29-0.30 (three runs each); the run's digest and the films of a torn body the same byte for byte | `kits/gen3/app/model_meshes.cpp`, `games/q3/client/q3_things_meshes.cpp` |
| A map's rebaked light (`r_rebake`) is read in one call a file (`core::read_file`), its two bakes side by side, and the ratio of the two smoothed on every core. Each was read a byte at a time and smoothed on one thread. Loose files, enhanced sounds, saves and the rerelease's archive are read in one call too | Quake demo1, r_quality 5, enhanced cache with e1m3 rebaked, 4-core container: `load.read.rebake` 119-122 → 42-45 ms, `load.read.sky` round it 138-141 → 60-63; the run's digest unchanged | `client/world/world_draw_read.cpp`, `classic/enhance/cached.cpp`, `kits/bsp/light_sources.cpp` |
| `core::read_file` asks the system for the whole file on an unbuffered `FILE`, and the search path's packs are read by it. A C++ stream's read goes 4 KB at a time in libc++ (macOS), whatever its size | 20 texture files read 20 times with clang and libc++ in the container: 384,806 reads, 3.4 GB/s → 13,206 reads, 7.4 GB/s; with libstdc++ a 32 MB file 6.5 → 5.7 ms | `engine/core/read_file.cpp`, `engine/vfs/search.cpp` |
| The bake thread's work split in three (the moon's maps; the moon's face and the stars; the noise, marks and colours), each threaded within, so a load that comes soon after the window opens waits for less | not yet timed on the Mac, where the first load waited 21 to 24 ms in `sky.stars_moon` | `engine/render/bakes.cpp`, `moon.cpp` |
| The far land's mesh is built with the load only at the skies' top stop, which alone draws it (`r_skies_quality` high: r_quality 9 and 10); below, it is left to the first frame that asks. Every modern load built it, kept the bake pool busy with it and waited for its end. MetalFX's side device and pass are made when the upscale first wants them, not by every load | Quake demo1, r_quality 5, enhanced cache with e1m3 rebaked: 4-core container, `load.world` 3.4-3.5 → 2.5-2.6 s, `load.read` 0.56-0.59 → 0.43-0.47 s. On an M3 Max the two were 77 and 27 ms of the load. The run's digest unchanged | `client/world/world_draw_read.cpp`, `client/world/world_draw_internal.hpp` |
| The map's read does its waiting side by side: the models are opened first and their enhanced skins unpack on threads of their own while the scene is read (`start_models`, `finish_models`), and so do the rebaked light and the search of the palette for the classic grade; the textures' atlas and the relief's mips are laid on every core; and the 3D-card look's second set of every texture is made only for a world read in that look (`look::read_for_gl`), half the atlas and about 50 MB of the GPU's memory in every other. No bit of any picture changes | Quake demo1, r_quality 5, enhanced cache with e1m3 rebaked: 4-core container, medians of three runs each in turn on a busy host: `load.read` 536 → 376 ms (at most 0.7 of it the palette, from 18; the rebake 43 → 0.4), `load.bsp` about 320 → 215. Quake II demo2 359 → 239 ms and Quake III four 583 → 406 ms of `load.read`, one run each. The runs' digests and four stills of each game, modern, and of Quake's `vid_ref gl` classic look, are the same bit for bit | `client/world/world_draw_read.cpp`, `world_models_read.cpp`, `bsp/app/draw_data_atlas.cpp` |
| The enhanced cache's pictures are read straight off the disk (`StoredPng`): they lie there uncompressed, yet most of a read was two checksums and three copies. A wall's relief takes the channels it wants from its three files a row at a time. The textures go largest first, on up to 16 threads of the read's own (`core/side_work.hpp`; the shared pool has 8 and serves one call at a time), so no big one is begun last; the rebaked light starts first and is smoothed on such threads too, its sums across a row at once (78 → 45 ms on one core); the listed models are made side by side before the list is walked; and the skins' unpacked copies are shared, not copied, and shrunk a row at a time | Quake demo1, r_quality 5, enhanced cache with e1m3 rebaked, 4-core container: medians of three runs each in turn, `load.read` 274 → 157 ms (`load.read.scene.textures` 112 → 55, `load.read.models` 113 → 47); Quake II demo2, no enhanced cache, 234 → 191, one run each. The runs' digests and four stills of each game, modern, and of Quake's `vid_ref gl` classic look, are the same bit for bit | `classic/enhance/stored_png.cpp`, `cached.cpp`, `core/side_work.hpp`, `bsp/light_sources.cpp`, `client/world/world_models_read.cpp` |
| The same pictures read 128 KB at a time on the Mac too: its standard library fills a stream's read of any size 4 KB at a time unless the stream is given a buffer before it is opened (`StoredPng::open`). A glow is read a row at a time instead of as a picture of its own. And the atlases' levels are no longer written to zero, then filled, by one thread each: they are left unwritten and filled in 2 MB pieces side by side (`bsp/app/texels.hpp`) | Twenty of the cache's files read twenty times on the container with the Mac's kind of library (libc++): 384,806 reads and 3.4 GB/s → 24,406 and 5.8 GB/s. Quake demo1, r_quality 5, enhanced cache, 4-core container, three runs each in turn: `load.read` 173-183 → 164-169 ms, the atlases made 13-21 → 7-14. The runs' digests and four stills of each game, modern, and of Quake's `vid_ref gl` classic look, are the same bit for bit | `classic/enhance/stored_png.cpp`, `cached.cpp`, `bsp/app/texels.hpp`, `draw_data_atlas.cpp` |

What is left of the load is the materials' read and scene (~0.65 s) and the materials' own
pipelines.

The frame: at 480x270 a classic frame is about 1.6 ms of fixed cost and the rest the map's
pixels in llvmpipe's raster (`material.show`); 240x135 plays at 277 fps, 960x540 at 79. The
modern look's `sky.tables` is 22.4 ms a frame on lavapipe, 21.4 of it the shafts' volume (128 x
72 x 32 rays' cloud shadow): any cut there changes the picture, so it waits for a decision.

### Our things in a full match

One recording (q3dm17, sixteen bots under `cr_items se`, a free spectator above the map with about
twelve of them and most of its items in view) played by `se -timedemo` at 640x360 in the modern look, in
the container on Mesa's llvmpipe: 845 frames, two runs of each but the parts, medians.

| Drawn with | Frame | GPU span |
| --- | --- | --- |
| The game's own weapons and items | 51.6-52.5 ms | 45.0-45.8 ms |
| Ours, whole at every distance | 60.5-61.0 ms | 56.3-56.5 ms |
| ... with the game's own items on the floor | 52.4 ms | 48.0 ms |
| ... with the game's own weapons in the players' hands | 57.4 ms | 53.5 ms |
| ... without their normals and roughness | 59.4 ms | 55.4 ms |
| Ours, two coarser levels for where they are small (45% and 25% of the triangles, `morph::coarser`, `games/q3/client/q3_own_items.cpp`) | 53.9-54.1 ms | 49.3-49.4 ms |

The parts were found with each switched off in a scratch build. `r_lodbias -2` draws every level
whole again. At 15% the last level cost 1 ms less and lost the painted band off a box of shells.

### Ours against the originals: the 95% line

The bar (Niclas, 2026-12-12): each game's classic build at `r_quality 0` plays its demos and loads
its maps at no less than 95% of the original's pace on the same machine. In the container the
fair original is its GL renderer on llvmpipe (ours draws through a software GPU too; the
originals' software renderers write their pixels straight to memory, which no GPU path can
match). The Mac's numbers (real GPUs) come from the combined run the Mac thread makes; they
fill the last columns.

On the Mac (M3 Max, main at d91e22c1a, 2026-12-22) every one is past the line, and past the original
itself: medians of three timedemos each, ours at `r_quality 0` in the renderer named against the
original's own.

| Demo, size | Renderer | Original, fps | Ours, fps | Share | Ours, slowest 1% |
| --- | --- | --- | --- | --- | --- |
| Quake `demo1`, 1280x720 | software | 353 | 866 | 245% | 401 |
| Quake `demo1`, 1280x720 | GL | 963 | 1184 | 123% | 392 |
| Quake II `demo1`, 1280x720 | software | 296 | 663 | 224% | 306 |
| Quake II `demo1`, 1280x720 | GL | 261 | 908 | 348% | 370 |
| Quake II `demo2`, 1280x720 | software | 269 | 731 | 272% | 328 |
| Quake II `demo2`, 1280x720 | GL | 258 | 1048 | 407% | 359 |
| Quake III `four`, 1280x720 | GL | 432 | 1526 | 353% | 466 |
| Quake II `demo1`, 480x270 | software | 745 | 1019 | 137% | 427 |
| Quake II `demo1`, 480x270 | GL | 272 | 1201 | 442% | 428 |
| Quake II `demo2`, 480x270 | software | 704 | 1137 | 162% | 463 |
| Quake II `demo2`, 480x270 | GL | 255 | 1371 | 538% | 546 |

Again on 2026-12-26 (main at c292e1b2, the same Mac, `r_quality 0`, medians of three): the share is
against the same originals.

| Demo, size | Renderer | Ours, fps | Share | Ours, slowest 1% |
| --- | --- | --- | --- | --- |
| Quake `demo1`, 1280x720 | software | 1210 | 343% | 651 |
| Quake `demo1`, 1280x720 | GL | 1696 | 176% | 713 |
| Quake II `demo1`, 1280x720 | software | 1173 | 396% | 598 |
| Quake II `demo1`, 1280x720 | GL | 1817 | 696% | 772 |
| Quake II `demo2`, 1280x720 | software | 1145 | 426% | 585 |
| Quake II `demo2`, 1280x720 | GL | 1730 | 671% | 717 |
| Quake III `four`, 1280x720 | GL | 1668 | 386% | 757 |
| Quake II `demo1`, 480x270 | software | 1809 | 243% | 866 |
| Quake II `demo1`, 480x270 | GL | 2099 | 772% | 1029 |
| Quake II `demo2`, 480x270 | software | 1712 | 243% | 788 |
| Quake II `demo2`, 480x270 | GL | 1996 | 783% | 842 |

Quake II `demo2` at 480x270 in the software look, both games timed again side by side that evening
(four runs each): 1730 fps against the original's 894, 193%, no frame over 1.7 ms. Ours drew
offscreen and the original filled a hidden window, so that pair is not quite like for like.

The container's numbers, and the Mac's before the classic look's frame was cut:

| Game, demo, 480x270 | Original GL (container) | 95% of it | Ours (container) | Ours on the Mac / best original on the Mac |
| --- | --- | --- | --- | --- |
| Quake III `four` | 260 fps | 247 fps | 180-190 fps (72%) | about 290% |
| Quake `demo1`-`demo3` | 454-476 fps | 431-452 fps | 16-19 fps (4%) before PR 2455, 35-38 after | 76-82% at 480x270; 49-62% at 1280x720 (450-539 against GLQuake's 872-1032) |
| Quake II `demo1`-`demo2` | 100-112 fps | 95-106 fps | 13-15 fps before PR 2455, 24-29 after | 71-85% at 480x270 against the software renderer (617-763 against 869-894); 109-130% at 1280x720 |

The Mac's earlier run (M3 Max, main at f90db9e, the classic look at `r_quality 0`, warm caches): Quake III
passes with room to spare and Quake II passes at 720p. Quake is the one below the line at every
size, and Quake II only at the small size against its software renderer. Both of those are frames
in the hundreds where a fixed cost a frame decides (a 1 ms frame is 1000 fps): ours spends about
1 ms more a frame than GLQuake at 720p.

| Load on the Mac (warm) | Original | Ours |
| --- | --- | --- |
| Quake | about 40 ms | 238 ms warm, 308 ms with our pipeline cache cold, 1164 ms the day's first run (the OS's shader cache cold too) |
| Quake II | 1790-2270 ms | 295 ms |
| Quake III | 232-319 ms | 294 ms |

Our pipeline cache on the Mac holds 3.2 MB after these runs.

| Load, container (ours: `se +map`, the default look; e1m1 at `r_quality 0` 2.02 s, at 10 1.99 s) | Original (whole start to in-game) | Ours (the map alone, warm cache) | Ours (start to the map's first frame) |
| --- | --- | --- | --- |
| Quake `e1m1`, `dm2`, `start` | 1.25-1.4 s | 2.0-2.5 s | 3.9-4.6 s |
| Quake II `base1`, `q2dm1` | 1.8-2.3 s | 2.1-2.8 s (base1 6.5 s cold) | 4.2-4.7 s |
| Quake III `q3dm17` (four) | | `load.world` 2.0-2.5 s, 1.2 s after PR 2455 | |

Where the container's gap is (Quake III, the one game whose classic frame draws only its own
passes): the fixed cost of a frame is the original's (240x135: ours 3.6 ms, the original's 3.5);
the pixels cost ours about twice what they cost the original (960x540: ours 12.7 ms a frame, the
original's 7.0), and nearly all of that is the map's material pass (`material.show`) in
llvmpipe's raster. The engine's own frame (submission, the frame's passes, the wait) is not the
gap. Where a map's load goes (Quake's e1m1, `perf` over the start): the classic look made 79
pipelines (1.1 s of waiting; `--log=gpu=debug` lists them), most of them the modern look's, and
the far land's mesh (0.75 s on four cores) that the classic look never draws; both are the game's
choices, taken up in PR 2455 and after.

### Quake and Quake II beside their originals

The same container and size (480x270), the originals' own timedemos through their agent tools
(software renderer, and GL on llvmpipe under a virtual display), ours by `se-timedemo
--look=classic` on a release build of the two games (`SE_GAMES=q1;q2`):

| Demo | Original, software | Original, GL | Ours, classic |
| --- | --- | --- | --- |
| Quake `demo1` | 812 fps | 476 fps | 18.6 fps (GPU span 52.8 ms; `load.world` 1.7 s) |
| Quake `demo2` | 872 fps | 454 fps | 18.9 fps (GPU span 52.2 ms) |
| Quake `demo3` | 847 fps | 457 fps | 15.7 fps (GPU span 61.7 ms, `sky.tables` 27.7) |
| Quake II `demo1` | 436 fps | 100 fps | not played: `se-timedemo` refuses Quake II's recordings |
| Quake II `demo2` | 409 fps | 112 fps | not played |

Quake's classic frame draws the modern passes as well: `sky.tables` 20.4 ms (the shafts), `bsp`
13.0, the particles 4.3, `bloom` 2.9, `bsp.ids` 2.5, `post` 2.2, `clouds` 1.3, `hiz` 1.0, where
Quake III's classic frame spends 0.9 ms on the GPU in all. Which passes a look encodes is the
game's choice; the engine's own passes are unchanged by it.

## Bot maps

`botmap_build` over the eight multiplayer maps that ship no bot map, an optimised build in the
4-core Linux container: one build a process, its whole time and its peak resident memory. After is
one build at a time. Before is three at a time on the same machine; the two builds taken alone since
were mp_base 38.8 s and mp_beach 110.0 s, so read the gain as 7 to 9 times where that column says
more. Every bot map has the same bytes before and after.

| Map | Before, three at a time | After | Peak memory |
| --- | --- | --- | --- |
| mp_assault | 190.6 s | 9.9 s | 1069 → 533 MB |
| mp_base | 71.9 s | 5.7 s | 609 → 384 MB |
| mp_beach | 191.8 s | 11.9 s | 1081 → 648 MB |
| mp_castle | 166.2 s | 11.0 s | 927 → 552 MB |
| mp_depot | 387.7 s | 24.1 s | 1840 → 969 MB |
| mp_destruction | 308.6 s | 9.2 s | 1114 → 586 MB |
| mp_sub | 192.0 s | 19.2 s | 1596 → 940 MB |
| mp_village | 142.8 s | 9.3 s | 1203 → 677 MB |

| Change | mp_beach, alone | Where |
| --- | --- | --- |
| The tree's sides, boxes and candidate planes lie in flat lists, a plane already weighed at a node is not weighed again, a plane that cannot win is left early, and the parts below 256 pieces are cut on threads of their own and put together in one order | the tree 63.0 → 5.7 s | `bsp/compile/tree_split.cpp`, `geom.cpp` |
| Leaves no body can stand in are shut before the portals, so none is made between two of them; the check of each leaf's middle asks a grid of brushes | portals and check 6.0 → 1.9 s | `bsp/compile/tree.cpp`, `gen3/botmap_space.cpp` |
| A join of two areas refused once is not tried again until one of them changes; clusters look areas up by a stamp and a search in a sorted list; the space is let go before the ways | areas 3.3 → 1.6 s | `gen3/botmap_areas.cpp`, `botmap_clusters.cpp`, `botmap.cpp` |
| Pairs whose boxes are out of reach are skipped, the grid of areas is bits, and the running jumps and ledges run on threads, 32 areas a piece | ways 37.7 → 2.8 s | `gen3/botmap_ways.cpp` |

## r_gore's torn pieces in Quake III Arena

`labs se-timedemo --basedir=<q3> --game=baseq3 --demo=demos/four.dm_66 --size=640,360
--look=modern --cvars="r_gore 1"` (and `"r_gore 0"`) on a release build of the one game, in the
4-core Linux container with `LP_NUM_THREADS=0`: `cpu.world`, each frame's median. A torn piece was
built again every frame: its skin posed and its normals worked out over the whole figure, the
figure's three parts blended and lit vertex by vertex, its caps. Now each piece keeps the meshes it
was last built as and draws them again while none of its points has moved; a shot's light that
moves by only colours its vertices again. A run that rebuilt every piece beside each reuse found
14,000 reuses byte for byte the same as the rebuild.

| | r_gore 1 | r_gore 0 | What r_gore costs | Where |
| --- | --- | --- | --- | --- |
| Before | 4.76 ms | 2.83 ms | 1.93 ms | |
| A piece's meshes kept while it lies still, its light recoloured | 3.91 ms | 2.89 ms | 1.02 ms (−47%) | `games/q3/client/q3_things_meshes.cpp` (`add_gore`), `Q3MeshList::append` |

The pieces' steps then made `add_gore`'s long frames: 81% of its time was stepping the pieces'
bodies, in frames where up to 39 pieces were stepped and 29 of them awake. A torn piece keeps the
whole body's points, and its landing test counted the ones it does not hold, which lie scattered,
so a still piece never fell asleep; and every piece past the 16 drawn was stepped unseen until an
older one went. Now a piece lands and rests by its own points, and past 16 the oldest goes. Timed
around `add_gore` on the same run (1,085 frames with gore, an instrumented build):

| | Mean | Median | 99th percentile | Worst | Body steps |
| --- | --- | --- | --- | --- | --- |
| Before | 1.32 ms | 0.29 ms | 11.5 ms | 22.3 ms | 9,734 |
| A piece rests by its own points | 1.10 ms | 0.24 ms | 10.5 ms | 23.2 ms | 7,818 |
| No more than 16 pieces, the oldest dropped | 0.96 ms | 0.25 ms | 6.8 ms | 13.4 ms | 6,154 |

`cpu.world` on a plain release build, r_gore 1: 3.27 ms before, 2.92 ms after (`client/ragdolls.cpp`
`settle`, `ragdoll_own_points`, `step_gore_points`).

What is left is one step of a flying piece (about 0.1 ms: eight small steps over every point and
bone of the body it came from, the ones it does not hold too).

## The classic look's frame

`labs se-timedemo --basedir=<install> --game=<id1|baseq2> --demo=<demo> --size=480,270
--look=classic --cvars="r_quality 0; r_scale 1"` on a release build of the one game, in the 4-core
Linux container on Mesa's lavapipe, beside the original game's own timedemo of the same demo at
the same size (its software renderer, and its 3D-card renderer on Mesa's llvmpipe under xvfb).
The classic look read the sky's per-frame tables (the aerial volume and the shafts, 19-28 ms on
lavapipe) and built a bloom its post pass compiles out; now the tables are built only on a frame
whose sky asks (the exposure reads the sky's light), and the bloom only for the modern post.
`se-original`'s frames of six Quake spots are byte for byte the same before and after.

| Demo | Before | After | The original, software / 3D card |
| --- | --- | --- | --- |
| Quake `demo1` | 19.5 fps | 35.4 fps | 1194 / 464 fps |
| Quake `demo2` | 20.0 fps | 38.1 fps | 1328 / 492 fps |
| Quake `demo3` | 17.0 fps | 35.4 fps | 1161 / 486 fps |
| Quake II `demo1` | 15.3 fps | 28.6 fps | 533 / 157 fps |
| Quake II `demo2` | 13.4 fps | 24.0 fps | 597 / 191 fps |

The load: a world made in the classic look leaves its extras (the modern look's water, lava,
slime and flames, which the classic look hides, and their pipelines) to the first frame that draws
one (`make_extras_late`): `load.world` Quake `demo1` 2.6-3.1 → 2.0-2.1 s, Quake II `demo1`
3.3 → 2.5 s, `demo2` 2.8 → 2.1 s. The lab digests hold, `se-models`' switch to the modern look
mid-run among them. It leaves the modern frame's own passes the same way (the cloud, the contact
shade, the room probe and the far land: 13 of the 66 pipelines; `make_modern_late`): with the
engine's faster load beside it, Quake `demo1`/`demo2` 1.0-1.1 → 0.79-0.80 s. The rest of the
classic load: the pipelines' compile (about 0.5 s on lavapipe), the sky's creation (0.21 s) and the
beams' (0.12 s), and the read (0.08 s).

The originals draw on the CPU straight into an 8-bit picture; ours draws the same picture through
the GPU's passes, which lavapipe runs on the same 4 cores, so the container's gap is the software
GPU's, not the game's. What is left is the map's pass in the software look (`bsp`, 12-14 ms: each
face's 8-pixel spans and the palette's light) and its face numbers (`bsp.ids`, 2.5-3.5 ms).

## The single-player campaigns

Measured on the container's release build with monsters awake: `labs se-q2-map-sweep --game=<the
full game> [--mod=xatrix|rogue] --seconds=10` (every map of the folder on the listen server at skill
1, its table "The listen's frame by map": the listen's frame, the server, the game's rules and the
local client, on the wall clock) and `labs se-coop-sweep --game=<the pack> [--maps=<the pack's
maps> --progs=pack]` (co-op through every map of Quake and each mission pack; its run on the wall
clock). Every digest held: the labs' smoke digests and each real run's.

| Change | Quake II single-player maps, mean frame (us) | Worst map (us) | The Reckoning | Ground Zero | Where |
| --- | --- | --- | --- | --- | --- |
| Class names found in a table built once (`NameTable`: a chain by length and the first and last letter) where three lookups scanned every name with string compares, asked of every entity many times a frame: every monster against every trigger, every row of the world | 553 → 202 | 1281 → 452 (lab) | 755 → 226 | 891 → 307 | `games/shooters_edge/games/q2/defs/q2_names.hpp` |

| Change | Quake, co-op through every map (s) | Dissolution of Eternity (15) | Scourge of Armagon (16) | Where |
| --- | --- | --- | --- | --- |
| The contents grid (`contents_cells`, every map's start: up to four million cubes, each walked down the tree alone) found by halving ranges of cubes from the nodes their box crossed, the same grid cube for cube (`contents_cells_by_cube` holds it); with it, the QC mirror (every entity copied into the program's records at each call in, and back at each call out) reading its field offsets once a pass instead of once a field | 14.4 → 8.0 | 11.3 → 8.6 | 69.6 → 63.6 | `plugins/shooter/hull.cpp`, `games/shooters_edge/sim/qc_program.cpp` |

Quake II's leftovers (M98e), measured the same way (`--game=<a folder holding the base game and
both packs> --seconds=10`, the mean of the maps' mean listen frames; the sweep's whole run on the
wall clock, best of two). Every map's table matched before and after, the co-op sweep's pictures
were byte for byte the same, and a build that checked each list against every entity's class at
every monster's touch (104 maps, 20 s each) found none missing:

| Change | Base game, mean frame (us) | Worst map (us) | The Reckoning | Ground Zero | Where |
| --- | --- | --- | --- | --- | --- |
| The native protocol's rows: a row equal to the one handed to the replication last frame is not set again (it would be normalized to the same values), and the rows' index by id built once a frame instead of a search for every entity seen | | | | | `games/shooters_edge/games/q1/net/qw_native_ents_server.cpp` |
| What a monster's move can set off (jump pads, gravity, triggers, pushes, teleporters, door fields) listed once a frame by class, instead of every monster asking every entity its class; an entity appended later in the frame is still scanned | | | | | `games/shooters_edge/games/q2/server/q2_map.cpp`, `q2_targets.cpp`, `q2_monsters.cpp` |
| All of the above | 152 → 117 (−23%) | 351 → 292 | 155 → 118 (−24%) | 168 → 119 (−29%) | |

| Change | Every map started and run, base game (s) | The Reckoning (25 maps) | Ground Zero (32) | Where |
| --- | --- | --- | --- | --- |
| A listen server reads the window's game folder in place instead of copying it whole (about 190 MB of packs) at every map's start; Quake's listen too | 5.8 → 3.4 (−42%) | 4.4 → 2.4 (−47%) | 5.4 → 3.0 (−45%) | `games/shooters_edge/games/q1/net/qw_game_open.cpp` |

### The rules' frame against the originals

A demo runs no monsters, so the 95% line above says nothing of a campaign. This is the server's own
frame with the monsters awake, on one container: the originals' profiled as they play each map, ours
by `labs se-coop-sweep --game=<Quake> --seconds=10` (its table "The server's frame by map") and
`labs se-q2-map-sweep --game=<Quake II> --seconds=5`, before and after run in turn. Two rounds each,
idle machine, microseconds a frame.

| Quake map | Original | Ours before | Ours after |
| --- | --- | --- | --- |
| `start` | 34 | 14-15 | 13 |
| `e1m1` | 46 | 26-27 | 16-17 |
| `e1m3` | 64 | 87-91 | 47-49 |
| `e2m7` | 83 | 113 | 41-45 |
| `e4m3` | 76 | 110-112 | 39 |

| Quake II map | Original, a second of play | 95% of its pace at our 40 frames a second | Ours before | Ours after |
| --- | --- | --- | --- | --- |
| `base1` | 4.6 ms | 121 | 73-88 | 52-53 |
| `bunk1` | 5.5 ms | 144 | 170 | 124-126 |
| `city3` | 6.0 ms | 158 | 198-207 | 138-144 |
| `lab` | 4.9 ms | 129 | 189-192 | 125-136 |
| `power2` | 4.5 ms | 120 | 152-163 | 104-108 |

(Quake II's original runs its frame about 71 times a second and ours 40, so the pace is compared by
the second. Ours is the whole listen frame, the network's end and the local client in it.)

| Change | Where |
| --- | --- |
| Quake: the pool marks an entity the loop may have written (`EdictPool`: a byte an entity), and the QC mirror passes over eight unmarked and agreeing entities at a time instead of comparing each one's bytes at every think and touch | `genres/shooter/edict_pool.hpp`, `games/shooters_edge/sim/qc_program.cpp` |
| Quake II: what can stop a trace is listed; the four fields that decide it count their changes, so a trace knows whether the list still holds without a look at the entities | `games/shooters_edge/games/q2/server/q2_blockers.hpp` |
| Quake II: a class name carries the kinds it is, and the items, brushes, hurting fields, teams and drawn specials are listed, made again only when a name, an item or a team changed; most of the frame was cache misses, a dozen walks over every entity to find a few | `games/shooters_edge/games/q2/server/q2_roster.hpp` |
| Quake II: a free row that stands where it stood is not mirrored into the pool again | `games/shooters_edge/server/rules_world.cpp` |

Every run was the same before and after: Quake's campaign on our rules and on the game's own
program, Quake II's co-op sweep, its saves (the mission packs' too), a unit played by the script and
the shooter labs' digests. A debug build makes each kept list again at every ask, compares each
entity passed over, and stops at a difference.

### The QC mirror

The mirror was what was left of a Quake pack's frame: under Scourge of Armagon's own program it was
about 90 % of the whole run (`mirror_in` and `mirror_out`, about 1,000 entities a call, one call for
every think and touch). It now copies only what changed (M98c). By entity it keeps the loop's bytes
as they were copied in and whether the record and the loop's entity were last left equal both ways;
the VM marks a record written (`Vm::touched`: a field pointer handed out, STOREP, a clear). An
entity whose bytes still match and whose record is untouched is passed over in and out, since a
copy would write what is there already. A pass compares an entity's bytes with one `memcmp` (an
earlier try that compared the 61 mirrored values one by one skipped as many but cost as much as the
copy). The QC interpreter's handlers are threaded too, as the compiled-module VM's are.

Measured on the container's release build, `labs se-coop-sweep --game=<the full game> [--mod=...]
[--progs=pack] --quiet` on the wall clock. Every run's digest was the same before and after, and a
test runs a match with the kept mirror beside one that copies every entity at every call
(`full_mirror`) and holds both sides equal frame by frame.

| Change | Our campaign (32 maps) | Quake's own program | Dissolution of Eternity's | Scourge of Armagon's | Where |
| --- | --- | --- | --- | --- | --- |
| The QC interpreter's handlers threaded (alone: the sample interpreter 51 → 46 ms; a whole run unchanged, the mirror being most of it) | | | | | `kits/quakec/vm.cpp` |
| The mirror copies only the entities whose bytes or record changed | 4.7 → 3.7 s (−21%) | 5.3 → 4.0 s (−25%) | 4.7 → 3.4 s (−27%) | 43.0 → 24.2 s (−44%) | `games/shooters_edge/sim/qc_program.cpp`, `kits/quakec/vm.cpp` |

## The flow step on threads

`water::step_flow` splits its rows over `core::parallel_bands`. On the persistent pool a call
costs a wake-up, and under 64² cells (a small region, or a large one at a coarse tier) that
wake-up costs about as much as the rows it splits or more, so such a grid now runs on the caller
alone; the bits are the same either way, and 64² and up are unchanged. `water-cost`, release
build, ms a 1/60 s step with 8 workers asked (the one-thread time beside it):

| Grid as stepped | 8 asked, before | 8 asked, after | 1 thread |
| --- | --- | --- | --- |
| 32² (32² at tier 0) | 0.064 | 0.079 | 0.080 |
| 16² (32² at tier 1) | 0.0126 | 0.0100 | 0.0113 |
| 8² (32² at tier 2) | 0.0036 | 0.0017 | 0.0017 |
| 16² (64² at tier 2) | 0.0074 | 0.0050 | 0.0059 |

At the smallest grids the pool doubled the step; at 32² it was a wash within the container's
noise (±5%, and wider at these sizes). Where: `engine/water/flow.cpp`.

## Limp bodies' step

A dead biped of 15 bones falling and settling (24 deaths of 240 steps, the container's release
build, `ragdoll/body.cpp`): 62 → 39 µs a step. Three quarters of it was putting each bone back in
its shape, three small turns a bone a pass:

| Change | Why it holds |
| --- | --- |
| Each small turn a quaternion by its half tangent, not by a sine and a cosine, its length by one square root | Within the angle cubed over 12 of the same turn; the goldens moved in their last digits, every test of how a body falls passes as it was |
| The columns of a turn without the products by 0 and 1; each point's mass worked out once a step | The same bits |
| A twist's arctangent only near its bound (an arctangent is never more than its tangent) | The same bits |

Not taken: a turn found exactly in one step (33 µs). The slow approach about a long bone's own line
is what stops a landed body ringing, and its skin stretched further.

## A torn body's inside

`carry_raw`, a call a frame for each body with a joint torn, carried every stump a tear could ever lay
bare: 7,600 to 12,800 vertices on seven creatures of 250 to 870 vertices, of which one to three joints'
worth are drawn. Now it carries those, and the rest wait at their part's centre. The best of 300 calls,
`-O2`, the container:

| Creature | Its own skin | The inside before | After |
| --- | --- | --- | --- |
| 254 vertices, 2 joints torn | 10 µs | 155 µs | 17 µs |
| 271 vertices, 3 joints torn | 7 µs | 73 µs | 13 µs |
| 495 vertices, 1 joint torn | 12 µs | 104 µs | 19 µs |
| 865 vertices, 1 joint torn | 19 µs | 154 µs | 21 µs |

Every vertex that is drawn keeps its bits. Where: `engine/ragdoll/carve.cpp`.

## Bodies in the frame

Shooter's Edge's dearest frames with fallen bodies, by `se-timedemo --frames=209,225,349` on Quake's
demo1 and `--frames=557,891` on Quake III Arena's `four` (a frame's zones past the run's median).

A thing out of sight for one frame forgot its light, so a view that jumped to a full room worked out
some 20 things' at once. It keeps it now while it stays where it was. `living.body`, the container:

| Frame of demo1 | Before | After |
| --- | --- | --- |
| 209 | +1.8 ms | +0.3 ms |
| 225 | +1.2 ms | not listed |
| 349 | +1.1 ms | not listed |

Quake III Arena placed, lit and copied every body each frame: 47,000 vertices and 198,000 indices with
14 down, 2.5 ms of it the copy. It takes only those in a cluster one of the frame's views sees (on
the mean 4.6 of ten on `four`), written once. The pictures are the same.

The whole frame on the M3 Max at 2560x1440, ms, two runs of each:

| Frame | Before | After | No bodies |
| --- | --- | --- | --- |
| demo1, 209 | 7.69, 8.24 | 4.37, 3.54 | 3.39, 3.40 |
| demo1, 225 | 5.63, 4.59 | 3.09, 2.62 | 2.54, 2.68 |
| demo1, 349 | 6.05, 5.26 | 3.45, 3.79 | 2.55, 2.82 |
| `four`, 557 | 7.09, 4.54 | 5.53, 5.59 | 3.71, 3.80 |
| `four`, 891 | 9.1 (one run) | 5.00, 5.20 | 4.61, 4.56 |

The median frame with bodies is 0.03 ms over the one without in both. What is left is the bodies'
physics (`fallen.step`): a recording's frame holds six steps and more, a frame of play about one.

Where: `games/shooters_edge/client/figures/figures_living.cpp`, `fallen_shape.cpp`, `fallen_meshes.cpp`.

## The upscalers from half size

Shooter's Edge draws at `r_scale 0.5` and enlarges the picture by `r_scale_smooth`. Quake's demo1,
`se-timedemo --stride=1 --clock=demo` at 2560x1440 with the modern look, M3 Max, frames a second
(medians of three runs unless said):

| | `r_quality` as the look sets it | its slowest 1% | `r_quality 5` |
| --- | --- | --- | --- |
| Full size (`r_scale 1`) | 209.1 | 111 | 304.9 |
| Half, smoothed over time (1) | 290.1 | 163 | 449.6 |
| Half, rebuilt over time, FSR 2 (3) | 284.2 | 162 | 339.8 (one run) |
| Half, MetalFX (4) | 179.6 | 111 | 204.1 |

**MetalFX is a choice of look here, not a speed-up.** At `r_quality 5` its own time
(`gpu.upscaler`) is 1.3 ms a frame, against 0.17 ms for 1's resolve and 0.77 for 3's, and the GPU
stands idle round it. A Metal System Trace of the same demo (medians over 722 frames; the trace
slows a frame a little):

| Where | ms |
| --- | --- |
| MetalFX's three steps | 0.40 + 0.51 + 0.51 |
| Idle, the scene's last pass to the side device's first | 0.38 |
| Idle, the depth unpacked to MetalFX's first step | 0.22 |
| Idle between MetalFX's steps | 0.05 + 0.28 (1.2 and more in a tenth of the frames, cause unknown) |
| Idle, MetalFX's last step to the bloom | 0.24 |

With both hand-overs free (0.6 ms) MetalFX would still take about 2 ms, and half size with 1
saves 1.0 to 1.3 ms of the GPU's span at 1440p, so they are left as they are. It also adds about 114 ms to the load that first makes
it. No stop of the quality ladder picks it. Not measured: larger windows, `r_raytrace`, other Apple
GPUs, Quake II and III, and how the upscalers' pictures compare.

## A picture read

`lab::read_png`, the reader of a folder of enhanced textures, was a quarter of Quake II's map load
on the M3 Max. Container, release, the same pixels compared over eight pictures:

| Change | Before | After | Where |
| --- | --- | --- | --- |
| A file of 4 MB read in one call, not a byte at a time | 5.3 ms | 0.7 ms | `core/read_file.hpp` |
| A 1024x512 picture unpacked: each row filter its own loop, the checksum's remainder every 5552 bytes and not every byte | 9.3 to 10.4 ms | 4.9 to 5.6 ms | `assets/image.cpp`, `core/inflate.cpp` |
| A 1024x896 RGBA skin as the cache keeps it (stored, not deflated): its zlib stream read where it lies in the file, its room made once, the checksum summed 32 bytes at a time, the rows put straight into the picture | 5.9 ms | 3.6 ms | `assets/image.cpp`, `core/deflate.cpp`, `core/inflate.cpp` |

## The sanitizer build

The debug preset (ASan + UBSan) compiled at `-O0 -g`; it compiles this tree at `-O1 -g1` now, and on
Linux links its programs at a fixed address. Each check UBSan inserts holds pointers to its source
line, and in a position-independent program each pointer is a relocation applied at every start:
47 million of them in the `labs` program, 1.1 GB of the file. Measured in the 4-core container, one
lab at its smoke flags at a time, every digest unchanged (all 376 labs):

| | Before | After |
| --- | --- | --- |
| `se-senses` | 30.1 s, 2.6 GB | 15.8 s, 1.5 GB |
| `se-pilot` | 19.6 s, 2.6 GB | 12.2 s, 1.5 GB |
| `se-q2-unit` | 29.8 s, 2.5 GB | 9.8 s, 1.4 GB |
| `se-bhop` | 226 s | 80 s |
| `labs` on disk | 4.0 GB | 2.0 GB |
| `build/debug` without the tests | 33 GB (some tests linked) | about 10 GB |

Every lab once, four side by side, takes 10 minutes. A compile costs about a quarter more
(22.7 to 28.0 s over 12 files). Where: `CMakeLists.txt` (`GE_SANITIZE`, `GE_DEBUGGER`),
`tools/precheck.sh`.

**The null and alignment checks are traps.** They guard every load, and each held 32 bytes for its
message, a dropped inline function's checks included: 1.7 GB in the labs, which grew the program
into the sanitizer's shadow memory (it never started) and then past the 2 GB a fixed-address program
can span (it did not link). As traps (`-fsanitize-trap=null,alignment`) they hold nothing. The
address sanitizer answers one with "ILL" and the stack by file and line
(`cmake/sanitizer_options.cpp`), and the program stops there, where the message let it run on. Same
container, digests unchanged:

| | Before | After |
| --- | --- | --- |
| `labs` on disk | 2.7 GB | 1.0 GB |
| its data at run time | 1.69 GB | 0.29 GB |
| `se-senses` at its smoke flags | 11.5 s, 2.0 GB | 13.6 s, 0.8 GB |
| `se-q2-unit` | 9.5 s, 1.9 GB | 6.3 s, 0.7 GB |
| `level-run` | 1.5 s, 1.8 GB | 0.9 s, 0.6 GB |
| `gpu_water_lab.cpp` compiled | 11.4 s, 5.9 MB | 7.5 s, 2.3 MB |
| `client/window/main.cpp` compiled | 39.4 s, 27.3 MB | 31.4 s, 9.1 MB |

## The load monitor

Does the run use the machine, or does most of it sit idle? `ge load --seeds=38` answers that for
a game's run, and `ge load --render` adds its frame loop on the GPU (the game's `gpu-load` lab).
The pieces:

| Piece | What it records or works out | Where |
| --- | --- | --- |
| Thread names | Each engine thread names itself (`pool 1`, `sampler`). The OS sees `ge-pool-1`. The main thread keeps the process's name, so a thread that carries it is one a library started | `engine/core/thread_name.hpp` |
| The timeline | A lane a thread: slices of work, spin and sleep (`GE_WORK`, `GE_SPIN`, `GE_WAIT`), nested by scope, written to the thread's own buffer without a lock. The worker pool's bands and waits are recorded through its listener, so a bake needs no line of its own | `engine/prof/timeline.hpp`, `engine/core/parallel.hpp` |
| The OS sampler | Every thread's CPU time and every core's busy share, every few milliseconds, including threads the timeline never hears (the GPU driver's, a software rasterizer's) | `engine/prof/cpu_sampler.hpp` |
| The analysis | Each lane's shares, how long exactly k threads worked at once, the efficiency (work over hardware threads × time), each frame's critical path (the main lane's own work, then each wait laid on the lane that ended it), the ideal frame (its work spread over every core, beside the GPU's), and findings | `engine/prof/load.hpp` |
| The charts | The lanes, the busy heatmap, the threads at once and each frame's stacked path | `engine/lab/load_chart.hpp` |

How to read the answer: the **efficiency** is the share of the machine the marked threads
kept busy. The **OS efficiency** is the same share measured from the process's CPU time, so it
includes spins and unmarked threads. A run whose OS efficiency is far above its efficiency has
work the timeline does not see. The **frames' bound** names what the median frame spends most
of its length on. When the **ideal** is well under the critical path, more threads or overlap
could win that time back.

### The GPU's lane, and the Mac

The `gpu` lane is built from each frame's pass timestamps (`gpu/timer.hpp`'s `start_ms`, counted
from the first pass's `begin_ns`) and placed on the CPU's steady clock by a calibration
(`gpu/clock.hpp`, M33b). Before the frames, `calibrate_clock` submits a render pass that clears one
texel and writes a timestamp into the frame timer's own query set (Metal stamps no empty compute
pass, and another set's stamps may count from another base; `gpu-clock-own-set-gap` measures that)
eight times, each on an idle queue, and reads the steady clock before the submit
and after the work is done. Each sample bounds the offset from both sides, the engine keeps the
tightest upper bound, so no pass is placed before its submit, and `gpu-clock-spread` is how late
the placement may be. A second calibration after the frames gives `gpu-clock-drift` and `gpu-clock-rate`, the GPU's
nanoseconds a CPU nanosecond between the two (`gpu-clock-same-rate` is 1 within 0.1%): a rate far
from 1 means the GPU's stamps count another clock, which no offset places. Metal on a Mac does
worse: its stamps jump between submits, so two calibrations a tenth of a second apart are held to
one rate (`gpu::steady`) before the lane is placed by them, and otherwise each frame's passes are
laid to end at its wait (`gpu-lane-by-clock` 0). The time from
a frame's submit to its first pass is the queue's: a `queued` sleep on the lane, so the frame's
`gpu` wait is split between the queue and the passes (`gpu-queue-median`). Every frame's lane must
start at or after its submit and end before its wait does: `gpu-lane-outside` counts the ones that
do not, and the lab fails on any. Without the timestamp tier the lane is laid from each submit, as
before.

On the container's software adapter (llvmpipe) the lane is named `gpu (software)`: its passes run
on the CPU, as the rasterizer's unmarked threads, so their cost also shows in the CPU's numbers.
That is an honest picture of the container, not of a GPU. On a hardware adapter, run:

```sh
make lab LAB=gpu-load PRESET=release ARGS="--frames=120"
```

Try CI's macOS runner (Metal) first. Use the Mac only for what that runner cannot show.

### What it found first

These were measured with the release build on the 4-core Linux x86-64 container, using the
software adapter:

| Run | Efficiency (marked threads) | Process CPU | Threads at once | What bounds the median frame |
| --- | --- | --- | --- | --- |
| `labs load` (the synthetic loop, 30 frames at 60 Hz) | 14.9% | 15.9% | 0.60 | the main lane idle, 8.7 of 16.9 ms; waits on the render thread 3.2 ms; ideal 3.9 ms |
| `labs gpu-load`, the open (seed 38's map built) | 45.4% | 44.1% | 1.81 | 70% of the open on one thread, 25% on all four: the serial stages between the pool's bakes |
| `labs gpu-load`, 60 frames of the bot's run | 0.6% | 69.2% | 0.03 | waiting on `gpu (software)`, 336 of 340 ms; the main lane works 1.0 ms; llvmpipe's four threads use 2.8 cores |
| `ge load --seeds=38`, 1200 steps paced at 120 Hz | 0.0% | 0.2% | 0.00 | idle: a step is 13 µs of its 8.3 ms slot |

On the container, then: the simulation leaves the CPU idle, the frame is all GPU, and the map's
open is the one place the CPU's spread matters. There, about two thirds of the time runs on one
thread. `ge load`'s open is short (0.8 ms) because the play contract reuses the map its pilot
built, so the open's spread is measured by the `gpu-load` lab, which builds the map itself.

## The weapon effects

Every hit, trail, ball, case and flame made anew (M132) against what they replace. An Apple M3 Max,
1280x720, `r_quality 5`, a recorded match of each game played twice with each build in turn; each
cell is the two runs' middle.

| | Quake III | Quake II | Quake |
| --- | --- | --- | --- |
| Frames a second, mean | 684 → 698 | 500 → 500 | 610 → 677 |
| The slowest 1% | 257 → 295 | 265 → 290 | 246 → 296 |
| The GPU's frame, median | 0.82 → 0.89 ms | 1.58 → 1.55 ms | 1.13 → 1.00 ms |
| The GPU's frame, 95% | 2.10 → 2.00 ms | 2.49 → 2.41 ms | 2.26 → 1.92 ms |
| Marks on walls, their pass | 0.02 → 0.09 ms | 0.03 → 0.05 ms | 0.02 → 0.04 ms |

Quake's flames alone went from 0.127 to 0.020 ms a frame. Quake III's median is the one loss, and
the marks on its walls most of it: they have depth, a slope and a light where the old ones were flat
pictures. What keeps them there:

- Most of a mark is soot and powder on a level wall. There the shader skips the march, the slope and
  the shade: 24 rocket craters over a 4 m wall went from 68 to 48 ms of the container's CPU
  (llvmpipe, 640x360, the frame less the same frame without them), the picture 73 dB or better
  against the one before.
- `prepare_strikes` tests each record against the view and draws the runs in sight only: a frame
  with no mark in view opens no pass.
- A mark's box is drawn by its near faces against the depth, so the marks of the rooms behind a wall
  shade nothing: 512 of them a metre behind the wall went from 0.38-1.00 to 0.12-0.24 ms of the
  container's pass time (four runs each). This came after the table and is not timed on the Mac.

The explosions march one ray a 2 x 2 block: a third of the cost at 960 x 540, the same picture.

## The slime

What the liquid adds to a 1280x720 frame: the process's CPU milliseconds with the pool less those
without it, the best of ten frames, the middle of three runs of each build taken in turn, on the
4-core Linux x86-64 container's software adapter (llvmpipe; `docs/liquids.md` § The acid). The scene
without the pool costs 280 to 310 ms there.

| View | The painted slime before | The acid |
| --- | --- | --- |
| Across the pool, from its rim | 344 ms | 367 ms (+7%) |
| Close up, standing over it | 414 ms | 522 ms (+26%) |
| Under it | 104 ms | 175 ms |

The acid's numbers hold the field's two steps a frame (384 by 384 cells), which the slime before had
not. What kept the rest near the old price, each found by leaving it out and measuring:

- The light (sun through the clouds, sky, room) once a vertex, not once a pixel.
- The gas as exact stretches of an exponential, five over calm slime and nine over any that reacts,
  not a march of samples.
- A stretch with too little gas to see reads nothing.
- The scraps look in the cells their size can reach (two on average), not in nine.
- The sun's highlight only where the sun is, the screen's reflection only where the surface mirrors.

On an M3 Max (Metal, 1920x1080, the modern look, each build run twice in turn), three views of e1m1
that a slime pool fills, the median frame and the liquid's own GPU time in it, milliseconds:

| View | Frame before | Frame now | The liquid before | The liquid now |
| --- | --- | --- | --- | --- |
| The first pool | 6.10, 6.06 | 5.26, 5.16 (-14%) | 3.36, 3.37 | 2.52, 2.51 |
| The pool from its walk | 5.69, 5.67 | 3.99, 4.00 (-30%) | 2.95, 2.94 | 1.51, 1.50 |
| The same pool, turned round | 5.96, 5.94 | 5.29, 5.11 (-13%) | 3.28, 3.30 | 2.66, 2.65 |

That GPU is faster with the acid where the software one is slower. Quake's demo2, which hardly shows
any slime, plays at 252 frames a second against 255.5, its slowest hundredth at 138 against 136; the
field's steps take 0.003 ms a frame there on average.

A pool that is not on the screen takes no step of the field, one over 8 m away or a late frame takes
wide steps, and no frame takes more than three. A recording played flat out shows it most: Quake II's
demo2 moves 0.1 s a frame, so before this every frame with a liquid in it took twelve steps. The same
machine, 1280x720, `r_quality 5`, two rounds of each build in turn:

| demo2 | Before | Now |
| --- | --- | --- |
| Frames a second | 497.0, 499.5 | 563.4, 561.5 (+13%) |
| The frame's GPU time, median | 1.568, 1.564 ms | 1.317, 1.318 ms |
| The field's steps, a frame on average | 0.240, 0.238 ms | 0.036, 0.037 ms |

Three stills of e1m1's pools are the same to the bit.

What the slime still costs in demo2 is mostly those steps, and mostly the timed demo's own: played at
the wall clock's pace at some 500 frames a second they cost nothing that shows, and drawing the slime
about 0.11 ms a frame (497 frames a second against 527 with `r_slime 0`). That GPU runs the steps
beside the walls and bills the walls' pass for part of them, so judge the slime by frames a second with
`r_slime` 1 against 0, never by one pass's row.

The things round the pools are measured each frame on the CPU: a figure within 3 m of a surface has its
box and its pieces taken off its posed points (`client/figures/figure_boxes.cpp`), for the water's rings and the
slime. In demo2 that is ten figures a frame, eight of them barrels, items and corpses that had not moved.
What stands as it stood a frame ago now keeps its box; the rest is posed a point once, not once a
triangle's corner, and what is upright is measured in one pass fewer. `se-timedemo --demo=demo2
--stride=1 --cvars="r_quality 5"` on the container, medians over 610 frames, the pictures the same bytes
and every one of 1,549 boxes the same bits:

| Zone | Before | After |
| --- | --- | --- |
| `world.extras` | 0.166 ms | 0.073 ms |
| the figures' boxes in it | 0.102 ms | about 0.022 ms |

## The living crust

Lava's surface before and after its rafts, on the Apple M3 Max at 2560x1440, `r_quality 10`, over the
first map's pool (`se-client`, two alternating rounds, the median; f72cbb4cf against 9f54dd841):

| | Before | After |
| --- | --- | --- |
| The whole frame | 9.96, 9.93 ms | 8.66, 8.69 ms (−13%) |
| The liquid pass | 5.12, 5.15 ms | 3.62, 3.56 ms (−30%) |
| The lava's maps | none | 0.004 ms, the mean over all frames |

The rafts move on the CPU, 30 steps a second whatever the frame rate. A step in the 4-core Linux
container (`-O2`, the mean of 1200; every raft, cell, glow and melt value the same to the bit over
twelve lakes with blows and legs in them):

| Change | 2048 rafts of 0.6 m | 1188 of 1.6 m |
| --- | --- | --- |
| The pairs read from spots laid out in the cells' order, a row's three cells as one run; the rafts sorted again only when some were born or touched (five times a step before); the melt's waves summed a row at a time, so four at once | 0.59 ms → 0.42 ms (−30%) | 0.45 ms → 0.25 ms (−44%) |

`gpu-lava` read the other way (1.5 ms a frame before, 3.9 ms after): its film moves the clock 0.2 s a
frame, six steps for each picture. Its `steady.*` costs are now taken at 100 frames a second.

## The air over a lava

The glowing area fog over a pool and the soot under it, against the lake's own marched smoke
(docs/liquids.md § The air over a lava), on the Apple M3 Max at 2560x1440, the modern look, `r_quality
10`, medians of four rounds in turn (6337ce33f against a4de35ffe, whose games laid no area fog):

| | Before | After |
| --- | --- | --- |
| The first map's pool, the whole GPU frame | 5.56 ms | 4.51 ms (−19%) |
| its liquid pass; the smoke's march (`lava.air`) | 2.55 ms; none | 1.31 ms; 0.33 ms |
| the area fog's two passes | 0.19 ms | none |
| Quake III's demo four, the whole demo | 253.6 fps | 262.1 fps (+3.4%) |
| its frames 1050 to 1080, over a lava | 143.5 fps, liquid 1.28 ms | 165.2 fps (+15%), liquid 0.32 ms, march 0.10 ms |

Nearly all of the liquid pass was one search: how much of the air a ray crosses stands over open lava.
It walked the cover twice a pixel, eight steps of four cells each. The heat now takes one cell a step
and no pixel of the melt itself asks for it; the smoke reads the melt's map. An early `discard` is
followed by a `return`: the rest of the shader still ran for that pixel.

## The living light

What a flying or standing guest (a rocket's light, a blast), the bounce and a lit body cost, before
and after (docs/rendering.md § The living light). The passes: a view of a deathmatch room (50,776
tiles, 227 lamps) at 320 pixels wide with guests in it, one of them flying 12 cm a frame, on the
4-core Linux container's software adapter. The bodies: `light_body` in the same container, microseconds
a body, two maps.

| What | Before | After |
| --- | --- | --- |
| `relight.guests`, one guest flying | 134.7 ms, 1145 tiles traced | 48.8 ms, 531 tiles |
| `relight.guests`, guests standing | the same as flying | nothing: their shadows are kept |
| `relight.bounce` | 17.9 ms | 8.2 ms |
| The world lit by it | 43.1 ms | 38.7 ms |
| A body lit, alone | 53, 113 µs | 45, 82 µs |
| A body lit, with a `BodyMemory`, walking | the same as alone | 13, 23 µs |
| A body lit, with a `BodyMemory`, standing | the same as alone | 0.1 µs |

What was taken out, each found by leaving it out and measuring:

- A guest's shadow is traced again only once it has gone 2 % of its distance to the tile (10 % for a
  tile out of sight), so a far wall is traced once for many frames of a rocket's flight.
- A tile looks at 26 rays first; where they agree, the tile takes their answer.
- The bounce sends in one frame and gathers in the next.
- A figure's shade turns one table of points by one rotation, instead of a sine and cosine a sample.
- A highlight's powers are products.

Still light is the same to the bit; a figure's and a blast's differ by 0.1 of 255 on average.

In the games, on the Apple M3 Max at 2560x1440, the modern look, frames a second and the CPU's
`living.body` (every figure's light) a frame. "Before" is the living light as it first landed:

| Demo | `r_living 0` | `r_living 1` before | `r_living 1` after | `living.body` before | after |
| --- | --- | --- | --- | --- | --- |
| Quake demo1 | 208 | 221 | 223 | 0.27 ms | 0.07 ms |
| Quake II demo1 | 217 | 204 | 214 | 0.69 ms | 0.22 ms |
| Quake II demo2 | 193 | 196 | 207 | 0.72 ms | 0.19 ms |
| Quake III Arena four | 210, rebaked lightmaps | 227 | 243 | 0.61 ms | 0.15 ms |

Of the figures' share, 4 to 40 % came from the engine's own work, the rest from every figure keeping a
`BodyMemory` and being asked every frame.

Then the walls. Parts of `relight_surface` left out one at a time, the same Mac, Quake II demo1, the
whole at 213 frames a second:

| Left out | Frames a second | `bsp` |
| --- | --- | --- |
| nothing | 213 | 1.66 ms |
| the figures' shadows on the walls | 252 | 1.24 ms |
| the lamps' highlights | 225 | 1.57 ms |
| the live bounce's read | 217 | 1.62 ms |
| the moving lamps | 218 | 1.60 ms |
| every still lamp, its shadows with it | 275 | 0.98 ms |

Eight figures in a room, counted: 73 % of the pixels asked three figures or more for a shadow, 24 %
stood in the cone of one, 9 % found something before the lamp. So a lamp now says which figures stand
which way (`render/relight_ways.hpp`), and a pixel asks those. The picture is the same but for a step
of 255 here and there. The same Mac, two rounds each, new light and old:

| Demo | `r_living 0` | `r_living 1` before | `r_living 1` after | slowest 1 %, `r_living 0` | after |
| --- | --- | --- | --- | --- | --- |
| Quake demo1 | 208 | 223 | 231 | 110 | 122 |
| Quake II demo1 | 218 | 214 | 228 | 88 | 93 |
| Quake II demo2 | 193 | 207 | 224 | 121 | 142 |
| Quake III Arena four | 210, rebaked lightmaps | 243 | 249 | 121 | 131 |

The bounce by the clock (`kBounceEvery`) saves nothing in a demo timed on its own clock, whose frames
are far apart; a game played past 150 frames a second gets it.

Then what a repair had cost. A figure's shadow follows the slope of the face it falls on, for a face
that asks; a wall never does, yet every pixel of one worked the slope out. It is now worked out only
where it is asked, and the rim's tile is picked without an array (`render/wgsl/relight.wgsl`).
The `gpu-relight` lab's five pictures are the same to the
pixel. The M3 Max at 2560x1440, the modern look, whole demos, medians of four rounds, before / after:

| Demo | `r_quality` | Average fps | Slowest 1 % | Whole GPU frame | `bsp` |
| --- | --- | --- | --- | --- | --- |
| Quake demo1 | 5 | 287.8 / 294.9 | 171.6 / 173.4 | 2.850 / 2.736 ms | 1.575 / 1.516 ms |
| Quake demo1 | 10 | 242.9 / 248.4 | 130.2 / 133.3 | 3.473 / 3.385 ms | 1.774 / 1.703 ms |
| Quake II demo2 | 5 | 263.6 / 266.7 | 161.6 / 161.9 | 3.265 / 3.229 ms | 1.583 / 1.547 ms |
| Quake II demo2 | 10 | 226.3 / 231.6 | 151.9 / 155.2 | 3.774 / 3.677 ms | 1.780 / 1.714 ms |
| Quake III Arena four | 5 | 248.0 / 248.9 | 125.7 / 127.3 | 3.406 / 3.389 ms | 1.733 / 1.723 ms |
| Quake III Arena four | 10 | 220.8 / 222.0 | 122.7 / 123.6 | 4.002 / 3.952 ms | 2.035 / 2.020 ms |

A wall with no relief map takes its bumps from its painted texture, and read twelve texels a pixel for
it; the slope between the four round the pixel says the same (`kits/bsp/app/bsp.wgsl`,
`relief_normal`; forest is at most 6 of 255 apart in any pixel). Return to Castle Wolfenstein, whose
walls are all such walls, 2026-12-27, the M3 Max at 2560x1440, `r_quality` 9, recorded demos standing
at six spots, medians of three rounds. The last columns are trials, never merged: what no door stopping
a lamp, and the walls in one flat light, would bring.

| Spot | Frame, `r_living 0` | Frame before / after | `bsp` before / after | Frame, no doors | Frame, flat light |
| --- | --- | --- | --- | --- | --- |
| escape2, first | 3.09 ms | 4.56 / 4.44 ms | 2.39 / 2.27 ms | 3.66 ms | 3.04 ms |
| escape2, second | 3.21 ms | 3.34 / 3.20 ms | 1.37 / 1.25 ms | 3.18 ms | 2.82 ms |
| forest, first | 5.75 ms | 5.86 / 5.68 ms | 1.67 / 1.50 ms | 5.51 ms | 5.04 ms |
| forest, second | 6.08 ms | 7.21 / 6.92 ms | 2.55 / 2.38 ms | 6.49 ms | 5.31 ms |
| mp_beach, first | 3.19 ms | 3.78 / 3.57 ms | 1.93 / 1.73 ms | 3.25 ms | 2.68 ms |
| mp_beach, second | 5.19 ms | 5.45 / 5.32 ms | 1.40 / 1.29 ms | 5.26 ms | 4.88 ms |

So the doors are the dearest part left: a lit pixel tests every door in its lamp's reach, and some of
escape2's lamps have more than 60.

## The sky as a lamp

What lighting the maps by the drawn sky costs a frame (`docs/rendering.md` § The living light): the
walls' shader is unchanged, so it is `update_sky_lamp` on the CPU, 9 to 11 µs in the release build on
the 4-core Linux container (the air kept while the sun stands, the clouds asked a few ways a
frame), and `relight.bounce`, which runs only while the sky's light has changed by 1 % or more.

The games with it, 2026-12-24, M3 Max, release, 2560x1440, r_quality 10, medians of four rounds, each
map's light cached first; before is main without it:

| Demo | Frame | GPU | `relight.bounce` (GPU) | `living.body` (CPU, mean) | fps |
| --- | --- | --- | --- | --- | --- |
| Quake demo1 | 4.22 -> 4.24 ms | 3.54 -> 3.55 ms | 0.043 -> 0.043 ms | 0.17 -> 0.26 ms | 229 -> 230 |
| Quake II demo1 | 3.83 -> 3.85 ms | 3.32 -> 3.33 ms | 0.148 -> 0.156 ms | 0.19 -> 0.26 ms | 259 -> 258 |
| Quake III Arena four | 3.67 -> 3.65 ms | 3.05 -> 3.06 ms | 0.094 -> 0.109 ms | none in sight | 259 -> 256 |

With `bsp.living`'s part (`update_sky_lamp`) the processor's work grows by 0.10 ms in Quake and 0.13 ms
in Quake II; the frame waits for the GPU there, so it does not show.

## One lamp's sums

The still lamps' light is most of the walls, so five ways to write it were timed on the M3 Max
(`se-timedemo`, `r_quality 5`, 2560x1440, medians of three rounds in swapped order, no GPU error).
Kept: a lamp's share of the diffuse light and of the highlight from one set of sums, the two
roots side by side, pi divided out, nothing returned early (`relight_lamp`,
`engine/render/wgsl/relight.wgsl`).

| Demo | `bsp` (ms) | GPU frame (ms) | Average fps |
| --- | --- | --- | --- |
| Quake demo1 | 2.061 → 2.015 | 2.928 → 2.866 | 288.5 → 292.9 |
| Quake II demo2 | 2.041 → 2.002 | 3.371 → 3.325 | 261.5 → 265.3 |
| Quake III four | 1.885 → 1.852 | 3.426 → 3.405 | 247.4 → 250.6 |

The slowest 1% did not move. Of four stills each in Quake and Quake III, 1 to 8 pixels a picture
differ, by one step of 255; `r_quality 0` does not use this light.

Tried and left out: one loop for still and moving lamps (2 % fewer fps), lamps too weak to see
left out before their sums (the same fps or 1 % fewer), and the figures' shadows worked out apart,
before the lamps (4 to 8 % fewer).

## A pass's time under its own name

The GPU's times come back a frame or more late, and were matched to the passes by their place in the
list. A pass that came or went in between moved every time after it to a neighbour's name: on the Mac
`bsp` read 0.15 to 0.5 ms low, `bsp.cull` up to 0.25 high, with single frames of a false 100 ms. Since
2026-12-23 a time keeps the name of the frame it was measured in (`FrameStats::timed`). The frame
rates and the whole GPU frame's median were right all along; small moves between passes in the tables
of earlier rounds are not to be trusted, those of the next section among them. Where the frame goes
since, the M3 Max at 2560x1440, the modern look at `r_quality` 5, mean ms:

| Demo | Whole GPU frame | The walls (`bsp`) | Next |
| --- | --- | --- | --- |
| Quake demo1 | 2.88 | 1.98 | bloom 0.22, post 0.20, water 0.14, morph 0.12 |
| Quake II demo2 | 3.37 | 1.96 | morph 0.27, liquid 0.22, bloom 0.22, post 0.15 |
| Quake III Arena four | 3.40 | 1.87 | relight.guests 0.25, liquid 0.24, material.over 0.23, bloom 0.21 |

## A discarded pixel

On Metal a fragment runs on to the end of its shader after `discard`: with one on its first line the
air over a lava took 1.361 ms, whole 1.360. A trial returned right after it in the 19 see-through
shaders that cut early. The M3 Max at 2560x1440, the modern look, medians of four rounds, before /
after:

| Demo | `r_quality` | Average fps | Slowest 1 % | Whole GPU frame |
| --- | --- | --- | --- | --- |
| Quake demo1 | 5 | 294.8 / 295.5 | 173 / 169 | 2.716 / 2.712 ms |
| Quake demo1 | 10 | 247.9 / 249.8 | 134 / 136 | 3.366 / 3.325 ms |
| Quake II demo2 | 5 | 266.6 / 266.7 | 158 / 154 | 3.203 / 3.206 ms |
| Quake II demo2 | 10 | 231.2 / 232.7 | 147 / 152 | 3.669 / 3.655 ms |
| Quake III Arena four | 5 | 247.6 / 249.4 | 122 / 123 | 3.372 / 3.343 ms |
| Quake III Arena four | 10 | 220.9 / 222.2 | 117 / 120 | 3.949 / 3.928 ms |

By pass: `marks` fell (Quake III 0.159 to 0.135 ms, Quake II 0.101 to 0.082, both at 10) and `water`
in Quake (0.203 to 0.188), but `over`, the small sprites and beams, ROSE in Quake II (0.107 to 0.118 ms at
5, 0.115 to 0.125 at 10, in every round). So the return stays in the marks, the water's layers and the
slime, and is out of everything drawn in `over`; that mix was not timed again. The pictures are the
same to the pixel either way (124 of 17 labs).

## A full server's tick, and the walls the processor sorts

2026-12-23, the 4-core container, release. Quake II's server: 16 of our bots for a minute
(`labs sebot-q2-duel --size=8 --slots=16 --minutes=1 --wire=1`, new here: `--slots` fills the server and
`--wire` prints every datagram's hash and the tick's mean, median and p99). The frames:
`se-timedemo`, the modern look, r_quality 5, medians of a CPU zone; pictures byte for byte the same.

| Change | Before | After | Where |
| --- | --- | --- | --- |
| Quake II's tick with 16 players, all below | mean 390 µs, median 251 | mean 250 µs, median 145 | the same 84,152 datagrams, byte for byte |
| A move lists once the entities it can meet, and the fields it asks first share one cache line | | | `games/q2/server/q2_map_trace.cpp`, `q2_server.hpp` |
| A frame compares the config strings as views and keeps an entity list only as far as the last one shown | | | `games/q2/server/q2_wire_state.cpp`, `games/q2/net/q2_net_server_frames.cpp` |
| Quake's tick with 16 players (`se-load --map=dm3 --players=16 --servers=1`): four times the box sweeps remembered | 238 µs | 225 µs | `server/bsp_map.hpp` |
| Quake II's visible set kept while the eye stays in its leaf; of the brush models only the moved ones' chunks sent | `bsp.cull` 0.71 ms | 0.06 ms | `kits/bsp/app/bsp_cull.cpp` |
| The sky texture's rectangle found once a map, not from every vertex each frame, with the row above | `world.bsp` 0.99 ms | 0.33 ms | `kits/bsp/app/bsp_draw_prepare.cpp` |
| Quake's demo1, the same two rows | `world.bsp` 0.25 ms | 0.18 ms | |
| Quake III's materials: the surfaces and leaves in sight kept the same way | `world.bsp` 0.97 ms | 0.87 ms (the rest is its figures, gore and marks) | `kits/bsp/app/material_draw_prepare.cpp` |

The air's shafts (`sky.shafts`, a GPU pass) in a frame of the games that shows no sky face and no view
through a portal, mirror or teleporter, on a level that ends within 488 m of the eye, are walked only
near it (`client/world/world_draw.cpp`'s `air_ends_near`, asked after the map's cull, so it knows what is in
view). Median of the pass at 320x180 on the container's software renderer, modern look, r_quality 5:

| Demo | Before | After |
| --- | --- | --- |
| Quake demo1 | 17.7 ms | 4.2 ms |
| Quake II demo1 | 28.6 ms | 9.0 ms |
| Quake III Arena four | 22.6 ms | 7.8 ms |

The timedemos' pictures and seven rooms of e1m1 and base2 (`se-client`) are byte for byte the same.

## The software look's see-through layers

Quake II's software look blends its see-through faces a layer at a time. A face the map's visibility
hides from the eye now joins no layer (windows behind walls did), and a layer's passes touch only the
box of pixels its faces cover (`over_boxes`, `kits/bsp/app/screen_box.hpp`); `bsp_runs.wgsl` stops at
a run's start instead of reading its whole piece. base1's window, 2560x1440, M3 Max, GPU span, the
median of three runs of each build in swapped order (`se-client --spans=120`, the `classic` picture):

| Eye | Before | After | `bsp.ids.runs` |
| --- | --- | --- | --- |
| `60,20,60`, yaw 115 | 7.44 ms | 4.74 ms | 4.03 to 1.17 ms |
| `60,20,60`, yaw 25 | 6.45 ms | 3.45 ms | 4.00 to 0.94 ms |

The picture is the same to the pixel there and in 54 pictures from eleven maps.

**What index a colour is.** A liquid's face goes through the game's blend table by palette index,
and each of its pixels searched the palette for two colours, its own and the one behind: 512 texture
reads. base1's pool filling the view (M3 Max, 2560x1440, `319,680,-236`, yaw 90) spent 4.83 ms of
the classic look's 7.65 there, nearly the modern look's whole frame (5.01). The colourmap now
carries the palette's cells (`kits/bsp/app/palette_cells.hpp`): each cell of a 16 x 16 x 16 cube
of colours lists the indices that are nearest to some colour in it, 3.1 on average and 29 at the
most in Quake II's palette, so a colour is found in 3 reads and its cell's list, the first of equals
as before. Two million colours named the same index as the whole search. `bsp.liquids` on the
software adapter, `se-client --spans=6` at 640x360 beside a build, two rounds each: that pool 137
and 137 to 35 and 34 ms; waste1, with little slime in the view, 3.4 and 3.8 to 5.2 and 4.3 ms.
Eleven classic pictures of five maps are the same to the byte. On the M3 Max, 2560x1440, the display
off, two runs of each build, no pixel different:

| Eye, yaw 90 | GPU span | `bsp.liquids` |
| --- | --- | --- |
| `319,680,-236` | 7.63 to 4.12 ms | 4.81 to 1.30 ms |
| `319,680,-296`, under water | 8.24 to 4.27 ms | 5.43 to 1.48 ms |

## A large map's first frame

2026-12-24. `mge2m1`, one of the newest Quake maps, was drawn 42.9 s after it was asked for on the
M3 Max, 25.7 s of them one frame that stood still: a sample of its main thread showed the haze over
its slime (`bsp_fog`), whose rays straight up tried every triangle of the map. Another 15 s went to the
hearing table (`build_phs`) on the loader's thread. The container has no such map, so these are maps
it has, `-O2`, a build running beside:

| Change | Before | After | Where |
| --- | --- | --- | --- |
| The faces over a point found through a grid of the plan (`hip2m3`: 57 volumes, 30k triangles) | 1296 ms | 1.8 ms, the grid 4.1 ms | `kits/bsp/app/plan_faces.hpp` |
| The same on `r2m7`, 118 volumes | 2360 ms | 3.4 ms, the grid 4.2 ms | |
| Each distinct visible row summed once, over its bytes that hold anything, on threads of its own (`hip2m3`: 2439 clusters) | 82.9 ms | 38.4 ms | `kits/bsp/map.cpp` |
| The same on `r2m1`, 2195 clusters | 62.9 ms | 12.4 ms | |

The answers are the same, bit for bit, on the 40 largest maps of the first game and its two packs.

## A teleporter's water on the processor

2026-12-24. The M3 Max spent 0.77 ms of every frame on standing water by a round teleporter on q3dm17
with nobody touching it. `standing_field` worked out the arms round each body and each splash's crown
with sines and exponentials in doubles, cell by cell; a player walking through sets off three crowns as
wide as the sheet, a hitch nobody had timed. Both are now a length by the distance times a length by the
direction, in tables made once a frame (`engine/water/standing_field.cpp`), and the waves' step has no
branch in its middle. One round sheet of 128 x 93 cells, a body before it, microseconds, medians, in the
container, a build running beside:

| What | Clang `-O2` before | after | GCC `-O2` before | after |
| --- | --- | --- | --- | --- |
| The surface, nobody there | 65 | 13 | 55 | 24 |
| A body 1.9 m off | 362 | 35 | 363 | 65 |
| A body 0.6 m off | 954 | 59 | 991 | 91 |
| The same and a player walking through | 8032 | 175 | 9201 | 247 |
| The steps, a body before it | 31 | 5 | 25 | 25 |

The surface stays within 5 mm of the old one (0.3 mm RMS) where it stands out up to 0.7 m.

## A remix's archives

2026-12-25. A remix opens the other games' installs beside the played one, some of them several times
over (their things, one picture, a map looked for), and every search path held its archives' bytes
itself. An archive on disk is now one read-only copy however many search paths mount it, mapped on
Linux and the Apple systems so that only the pages read come off the disk (`engine/core/shared_file.hpp`,
`add_archive_file`). Quake on dm6 in the window, `cr_items q3`, four games installed (1.4 GB of
archives), release build in the container, three runs of each build alternated, the import done:

| What | Before | After |
| --- | --- | --- |
| Peak resident memory over a minute's play with the crosshair and the menu changed to other games' | 5.5 GB | 2.6 GB |
| Peak up to the map played | 3.8 to 4.2 GB | 2.1 to 2.5 GB (no remix: 2.1 GB) |
| The played game loaded to the remix ready | 1.0 s | 0.04 s |
| The remix ready to the map's load begun | 0.8 s | 0.08 s |

The after figures count 0.37 GB of mapped pages, which the system takes back when memory is short.
Windows refuses to replace a mapped file, so there an archive is read whole, once.

## Long work beside a game (M77ee)

`labs side-work` in the 4-core container, release flags: a stand-in for a game's frame (3 ms on its
own thread, 12 ms of one core on the shared pool, sixty a second) with a long job beside it. The
median of three runs of 900 frames; a frame is late past 16.7 ms.

| Beside the frames | Median | 95th | 99th | Late | The job got |
| --- | --- | --- | --- | --- | --- |
| nothing | 6.5 ms | 8.3 ms | 12.9 ms | 0.3% | - |
| the job on every thread, usual priority | 13.1 ms | 17.2 ms | 22.9 ms | 18.2% | 3.0 cores |
| on half the threads, usual priority | 9.3 ms | 10.1 ms | 14.7 ms | 0.4% | 2.0 cores |
| on every thread, lowest priority (what `beside_a_game` does) | 6.1 ms | 9.7 ms | 10.3 ms | 0.0% | 3.0 cores |

With `--memory`, where frame and job both wade through 8 MB a thread, every way costs more (the
machine's memory is shared whatever the priority) and the order at the frame's end is the same.

What the games gained when their long work moved onto it (release build, the same container, each
build twice in turn; the bytes made are the same):

| What | Before | After |
| --- | --- | --- |
| DM1's light rebaked by classic enhance | 10.0 s | 9.1 s |
| The same with a game's thread beside it (5 ms of work, sixty times a second) | 11.4 s, 141 and 160 frames late of about 670 | 10.8 s, 4 and 0 late of about 645 |
| A cancel while E1M1's light is worked out | 19.4 s | 4 ms |

Before, the light ran on the pool a frame needs, at the frame's own priority, and a cancel waited for
the map to end.

## The doors a lit pixel asks

A lamp of the living light named every door in its reach, up to 63, and each pixel it lit was tested
against all of them. On the M3 Max at 2560 x 1440 (`r_quality 9`), with no door tested at all the frame
fell by 0.78 ms at the dearest of six spots in Return to Castle Wolfenstein and by 0.02 to 0.43 at the
others; the 1,024 names shared by all lamps ran out on a map of 83 doors, and the lamps after that shone
through closed ones. Now a lamp leaves out the doors that stand before no tile it lights, most of them
in rooms its reach goes to and its light does not, and each cell of its square of 256 ways names the
doors that way (`render/relight_door_ways.hpp`). The test's level, 60 lamps with a reach of 29 to 103 m
among 83 doors, each lighting what lies within 8 m, 24,000 ways to what they light:

| | Before | After |
| --- | --- | --- |
| Doors a pixel is tested against, for each lamp that lights it, mean | 60 or so | 0.25 |
| Lamps worked out again while every door rests | all | none |

Every door that stands in a way is named (`tests/render_relight_door_ways_test.cpp`). On the M3 Max at
2560 x 1440 (`r_quality 9`, median of three rounds) what the living light adds to a frame of Return to
Castle Wolfenstein went from 1.13 to 0.78 ms at one spot of escape2, 0.81 to 0.30 in forest and 0.31 to
0.10 on mp_beach, every picture the same to the last pixel.

With the cheaper bumps and the games' doors in as well, all six spots were timed again beside the build
they were first timed on (the same machine and settings, ms, the median of three rounds):

| Spot | Whole frame before | After | What the living light adds, before | After |
| --- | --- | --- | --- | --- |
| escape2, first | 4.60 | 3.85 | 1.49 | 0.75 |
| escape2, second | 3.34 | 3.24 | 0.12 | 0.04 |
| forest, first | 5.96 | 5.57 | 0.19 | -0.16 |
| forest, second | 7.23 | 6.42 | 1.13 | 0.36 |
| mp_beach, first | 3.76 | 3.32 | 0.53 | 0.12 |
| mp_beach, second | 5.46 | 5.33 | 0.26 | 0.14 |

The living light leaves out the ambient occlusion's passes, which pays for part of it and at one spot
for more than all of it.
