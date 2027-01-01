---
name: platform
description: "Use for engine/platform in gameengine2: SDL3 behind a narrow API — the window and surface handles, keyboard/pointer/touch/gamepad input and rumble, the audio device stream, time, storage paths, and focus/pause."
---

# Platform (SDL3)

`engine/platform/` is the only directory that includes SDL headers. Everything above it
sees plain structs.

## What Fall Line needs from it (and nothing more)

- **Window**: create, resize, fullscreen toggle, DPI scale, and the native handles the
  GPU surface needs (`gpu` skill). Vsync is the GPU's job.
- **Input**: the window's own `InputSnapshot` (keys, pointer, focus, quit), and every input
  device as engine/input events through `devices.hpp` (keyboards, raw mice, gamepads,
  joysticks, wheels, touch; rumble, lights and force feedback back out) read in the same pump.
  The device side is the `input` skill's (`docs/input.md` § The platform backend).
- **Focus**: losing focus pauses the run clock; regaining it resumes with an empty
  accumulator (`engine/loop/run_clock.hpp`'s rule).
- **Audio device**: one output stream at the device's rate. The `audio` layer fills it.
- **Files**: the read-only asset path and a writable save directory, one file per stored
  key (settings, records, ghosts).
- **Time**: a monotonic clock for the frame delta only. The simulation never sees it.

## What is built (M6)

- `engine/platform/window.hpp`: `open_window`, `Window::native()` (X11, Wayland, a
  `CAMetalLayer` on Apple, Win32), `pixel_size`, `poll_input` into an `InputSnapshot`
  (keys by USB HID usage, the pointer, focus, resize, quit), `now_ns`, `display_available`.
- `cmake/SDL.cmake`: `GE_PLATFORM` and THE PIN (SDL's version and its archive's SHA-256).
  On Linux SDL needs the X11 and Wayland headers (`tools/setup-ubuntu.sh` installs them); a
  missing one fails the configure with the package to install.
- `games/fall_line/app/main.cpp`: the frame loop: input, focus pauses the run clock, the
  steps it grants, acquire, draw, present.

## What is built (M9a)

- `engine/platform/audio.hpp`: `open_audio` opens the default output as a 48 kHz stereo float
  stream and pulls it from SDL's audio thread (`AudioDesc::pull`, the synth's `render`); SDL
  converts to the hardware's rate. `frames_pulled`, `driver`, `pause_audio`, `resume_audio`,
  `audio_available`. The microphone (M17h): `open_audio_in` opens the default recording device
  as mono float at the rate asked for, and `read_audio_in` reads what was captured since the last
  read on the game thread (voice chat's `voice_sender_push`); SDL's dummy driver records silence,
  so `tests/platform_audio_test.cpp` runs it headless.
- `engine/platform/microphone.hpp`: a game's one `Microphone` over that (M191): `voice_device`,
  unplugged and back, `listen_played` and `read_audio_played` (what the device played, for the echo
  canceller), `voice_test`. Voice chat reads `Microphone::read`, never `read_audio_in` beside it.
- Headless, SDL's `dummy` driver (`SDL_AUDIO_DRIVER=dummy`) consumes the stream at the device's
  rate with no hardware: `tests/platform_audio_test.cpp` runs the real device path that way.
- On Linux SDL finds PipeWire, PulseAudio and ALSA by their headers (`libpipewire-0.3-dev`,
  `libpulse-dev`, `libasound2-dev`, in `tools/setup-ubuntu.sh`); without them it builds with
  the dummy and disk drivers only, and a desktop build is silent.

## What is built (M6a): frame pacing

- `engine/platform/pacing.hpp`: the pacing cvars (`vid_vsync`, `cl_maxfps`, `cl_maxfps_hz`,
  `vid_framelatency`, `vid_steady`, `scr_showfps`) and `framestats`; `pace` waits for the cap
  before the frame reads its input and records the interval; `game_dt` is the steady game time.
  The arithmetic is `engine/loop/pacing.hpp`, the frames in flight `engine/gpu/frame_gate.hpp`,
  the on-screen graph `engine/hud/frame_graph.hpp`. `docs/rendering.md` § Frame pacing has the
  order of a frame and why each default.
- `window.hpp`: `wait_until_ns` (sleep, then a short spin), `refresh_hz` (the display under the
  window), `set_swap_images` (Metal's drawable count; call it after every surface configure).
- `window.hpp`'s `set_pointer_picture` gives the system's mouse pointer a picture made by
  `engine/ui/pointer.hpp` (`docs/input.md` § The pointer's picture; the `pointers` lab). To see the
  system draw it here: a window under `xvfb-run`, `ffmpeg -f x11grab -draw_mouse 1`.
- The `pacing` lab models every strategy on a display: run it before and after any change to the
  loop's order, the gate or the swap chain.

## What is built (M188): the chosen screen

- `screen_settings.hpp`: `vid_fullscreen` 1 covers the screen in `vid_resolution`, when the display lists
  it; else, or with `vid_display` unplugged, in the display's own mode (`plan_full`, pure). A choice is
  tried (`try_screen`) before it is kept: the trial never touches the settings, so a game killed in a
  black mode starts as before. `follow_window_cvars` runs it; `covers_screen` is the truth while a trial
  runs (`vid_fullscreen` is only what was kept). `vid_modes` lists a real display's modes.
- The lists and the menu's rows know no window: `engine/ui/screen_modes.hpp`, `screen_rows.hpp`.

## Rules

- SDL is fetched with `FetchContent`, pinned to a release tag, and statically linked.
- Poll events once per frame on the main thread.
- The mobile builds (M11: iOS, iPadOS, Android) use SDL's iOS and Android backends through the same API. There is no web build.
- Headless tests never create a window. A test that needs one checks
  `display_available()` and skips without a display; in the container and on CI's Linux
  x64 rows it runs under `xvfb-run -a`.
- A new window system (Android, UIKit in M11) is a `NativeWindow::Kind`, a case in
  `Window::native` and a case in `engine/gpu/surface.cpp`, nothing else.

## Labs

- **`frame-pace`** (`engine/lab/labs/platform_frame_pace_lab.cpp`, a `bench`): the real
  window's loop presents the test scene N frames and reports the present intervals (mean,
  p50, p99, max) and the run clock's steps a frame, all `measured`. Run it as
  `xvfb-run -a build/debug/labs frame-pace` in the container, where Xvfb has no vsync and
  the intervals are the loop's own cost; pacing at vsync is a real-display check. Without a
  display it notes that and passes with the same digest, so `labs_smoke` never needs one.
