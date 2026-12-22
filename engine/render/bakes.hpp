// THE RENDERER'S CPU BAKES STARTED EARLY: the tables the passes make once on the CPU (the fire's
// blackbody rows, the clouds' 64^3 noise and billows, the decals' atlas of masks, the sky's star
// cells, the moon's face and the other moons' maps), begun on
// threads of their own while a game opens its window, so a map's load finds them made instead of
// making them on the load's thread. The sky's are on two threads beside the rest's, as a load
// needs them first.
//
// - Each table is a function-local static (`blackbody_rows`, `cloud_noise`, `cloud_detail`,
//   `mark_atlas`, `star_texture_bytes`, `prepare_moon_face`, `prepare_moon_maps`): C++ makes
//   it once and a caller that arrives while the thread is making it waits for that one, so the
//   bytes are the same whether `start_bakes` ran or not, and a program that never calls it (a test,
//   a lab) makes each table where it is first read, as before.
// - `start_bakes` is safe to call more than once; only the first starts the threads. They are
//   joined at exit, so a program that quits during the bake waits for it (a few hundred ms at
//   most).
//
// ge:summary The renderer's CPU tables (cloud noise, decal atlas) baked on a thread at start
// ge:keywords render bakes prewarm start_bakes load-time cloud-noise mark-atlas background-thread
// ge:keywords blackbody-rows star_texture_bytes prepare_moon_maps prepare_moon_face
// ge:skill render perf
// ge:test tests/render_bakes_test.cpp
#pragma once

namespace ge::render {

// Starts the renderer's CPU tables on threads of their own (once a process). Call it as early as
// the game knows it will draw: before the window, the device and the map.
void start_bakes();

// Waits until the threads `start_bakes` began have made every table (returns at once when none was
// started). For a test, or a caller that wants the time spent before it measures.
void wait_bakes();

// Whether the clouds' noise and billows (`cloud_noise`, `cloud_detail`) are made, without waiting:
// the thread bakes them first. False when `start_bakes` was never called and nothing read them.
bool cloud_noise_baked();
// The same for the decals' atlas (`mark_atlas`), which the thread bakes after the noise.
bool mark_atlas_baked();

}  // namespace ge::render
