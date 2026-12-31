Status: done
Milestone: **Frame pacing: the cap, vsync, frames in flight, the steady clock, the frame-time readout** (`docs/rendering.md` § Frame pacing)
Exit: Shooter's Edge paces its window by the player's cvars (vid_vsync, cl_maxfps, cl_maxfps_hz, vid_framelatency, vid_steady, vid_vsync_lag_fix, scr_showfps, framestats); the pacing lab shows the default's latency and judder below the old loop's; framestats on the Mac's ProMotion display shows 120 fps with no hitches
Labs: `pacing`

**First slice (in progress):** `engine/loop/pacing.hpp` (the cap's grid, the steady clock, the
frame-time record and its summary), `engine/platform/pacing.hpp` (the cvars, the precise wait,
`framestats`, the display's refresh, the swap chain's images on Metal), `engine/gpu/frame_gate.hpp`
(the frames in flight), `engine/hud/frame_graph.hpp` (`scr_showfps`), wired into Shooter's
Edge's window; the `pacing` lab. In the lab's model at 120 Hz the default (vsync, two images, two
frames in flight, steady) takes the input-to-picture lag from ~25 ms to ~16.6 ms with judder
under 0.05 ms, under both loads. `vid_vsync_lag_fix` (off by default) starts each frame just in time for its
refresh: ~8.8 ms under the light load.

**The Mac's first numbers (#625, 2026-11-10, demo playback):** the window holds 60 fps on the
120 Hz panel at every setting but `vid_framelatency 1`, which reaches 82 fps with ~11 ms a frame
waiting on the GPU: the GPU's frame is past a refresh, so vsync shows each frame for two. Fullscreen
at the panel's native size halves it again. The lag fix read a 0 ms frame because demos and joined
games presented outside the pacing; every present path now goes through it, and `framestats`
names the wait for a free image apart from the GPU's.

**The frame by part (`profile N`, 2026-11-25):** the console's `profile [frames]`
(`engine/prof/frames.hpp`, registered with the pacing) times the next frames by their timing zones
and names what made the slowest frames slow, with each part's heap allocations a frame. In the
container (llvmpipe, 320x180) the window's own CPU work on Quake's dm3 with three bots is a few ms
a frame (the bots about 0.9 ms, the rules 0.7, the world's prepare and encode about 1) against
150 ms or more of the software GPU's present and submit, so the slowness reported on the Mac is
read there next with `profile` and `gpustats`.

**Open:** the Mac's measurement again on a map (`framestats` windowed and fullscreen, with
`r_quality auto` so the GPU's frame fits `r_budget` 8.3 ms, the issue labelled `needs-mac`); Fall Line's window wired the same way
(its `vid_vsync` is latched today); the lag fix's margin measured on the Mac (`vid_vsync_lag_tweak` 0.5 to 2).

**2026-11-29 (the maintainer's roadmap review):** one Mac run (the measurement on a map, the lag fix's margin), then done; Fall Line's window is parked with Fall Line.

**2026-12-01 (the Mac's run, the lag fix's estimate):** on e1m1 at fullscreen 3456x2168 the frame
missed 60 (51.5 fps, 63 hitches) with `r_quality auto` held at 9 over `r_budget` 8.3 ms, and every
lag fix margin was worse than the lag fix off: its estimate read 25 to 44 ms against a 7 to 11 ms
frame and the rate halved. The estimate was timed from the frame's start to an idle GPU after a
wait for it, which serialized the CPU and the GPU and counted the queued frame and the display's
wait as this frame's. The engine now takes `frame_cost` (the CPU time to the submit plus the GPU
span from the frame's own timestamps, no wait; `tests/platform_pacing_test.cpp`). **Open:** Shooter's
Edge's loop moved to `frame_cost` and its wait dropped, then `frame_done` removed; the Mac's run again.

**2026-12-01 (Shooter's Edge's loop and `r_quality auto`):** the window loop no longer waits for its
GPU after the present: while the lag fix is on it calls `frame_cost` with the CPU time from the
frame's start to its present (less the acquire's wait) and the GPU span from the world's own
timestamps, a frame or two late. The run had stayed at level 9 because Shooter's Edge refused
`r_quality auto`; it is back on the levels (`games/shooters_edge/menu/quality.cpp`): after 30
frames to settle, each 60 frames' median GPU span is read against `r_budget` (8.3 ms); over it
steps one level down and that level becomes the ceiling, under three quarters of it steps one up
(no higher than 9); a new window size starts over; a level typed or a setting changed by hand ends
it (`tests/shooters_edge_quality_test.cpp`). **Open:** the Mac's run again.

**2026-12-01 (three swap images at 120 Hz):** the Mac's run at a779c2b with `vid_framelatency 2`
gave 77-99 fps with hitches, frames at 1 and 2 refreshes in turn; `profile 120` put 73-82% of the
frame in the swap chain's acquire and the rest of the CPU at 1.7-4.4 ms; `vid_framelatency 3` gave a
steady 120.0 fps, no hitches, jitter 0.33 ms, windowed and fullscreen. Two images were the fault:
at 120 Hz a refresh (8.3 ms) is shorter than a frame's CPU and GPU end to end, so the next acquire
waited for the display. A display of 120 Hz or more now always gets three images
(`kThreeImagesHz`, `swap_images_at`, `engine/platform/window.hpp`; `pace` sets them again when
the window moves across it; `tests/platform_pacing_test.cpp`); the frame gate still holds
`vid_framelatency`. The acquire's wait is never a frame's cost (`frame_cost`'s contract).
**Open:** the Mac's run again at `vid_framelatency 2` (three images, the gate at two).

**2026-12-01 (the Mac's rerun after #1849):** auto settled below 9 and the lag fix stopped halving
the rate (68 to 90 fps), but auto kept sinking to level 1 with the GPU at ~5 ms of 8.3, and the lag
fix's estimate read 12 to 13 ms: most of the frame was the wait for a free drawable, and the GPU
span (first pass to last) counted the GPU's idle gap before the pass onto the drawable. Both now
read the GPU's busy time on the passes, overlaps once and gaps left out
(`games/shooters_edge/client/window/gpu_busy.hpp`, `tests/shooters_edge_client_gpu_busy_test.cpp`).

**2026-12-01 (the Mac's run after #1859 and #1860, done):** release build on main 342f0ae, e1m1
turning, the 120 Hz panel, vsync (fifo), `vid_framelatency 2`, `vid_steady 1`, `r_quality auto`, 20 s
a phase. Windowed 2560x1440: 119.8 fps (1% low 90.1), jitter 0.28 ms, 2 hitches in 1024 frames, GPU
6.05 ms, auto settled at 9. Fullscreen 3456x2168: 120.0 fps (1% low 97.5), jitter 0.32 ms, no
hitches, GPU 5.28 ms, auto settled at 4. The lag fix at 0.5, 1 and 2 ms spare: 119.9, 120.1 and 120.0
fps with 2, 10 and 0 hitches; its estimate read 6.8, 8.2 and 7.6 ms. `profile 120` fullscreen with
the lag fix off: 120.1 fps, frame median 8.32 ms, worst 9.91; the acquire's 6.4 ms is the wait for
the next refresh. Fullscreen's auto stays at 4 with the GPU at 5.3 ms of 8.3 (under three quarters,
so the ceiling an earlier step down set holds it); a follow-up if the picture should climb back.
