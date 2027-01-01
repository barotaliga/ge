// A real window (engine/platform/window.hpp, engine/gpu/surface.hpp): it opens, its handles
// make a surface, and frames are drawn and presented at vsync with no GPU error. It needs a
// display, so it skips without one; CI's Linux x64 rows run it under a virtual X display
// (xvfb-run) on lavapipe with GE_GPU_REQUIRE=1, where a skip fails.
//
// ge:summary Tests for the window: open, surface, present at vsync, input poll
// ge:keywords test window surface present vsync xvfb display input poll
// ge:skill platform gpu testing
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/surface.hpp"
#include "gpu/test_scene.hpp"
#include "gpu_support.hpp"
#include "platform/devices.hpp"
#include "platform/window.hpp"
#include "platform/window_cvars.hpp"
#include "ui/pointer.hpp"

TEST(a_window_presents_frames) {
  if (!ge::platform::display_available()) {
    if (ge::test::env_on("GE_GPU_REQUIRE")) {
      ge::test::fail(__FILE__, __LINE__, "no display, and GE_GPU_REQUIRE=1: run under xvfb-run -a");
    } else {
      ge::test::skip("no display to open a window on (xvfb-run -a provides one)");
    }
    return;
  }
  // A virtual X server starved of CPU (CI runs the tests four at a time) now and then refuses a
  // connection ("Failed to connect to the X11 display server") right after the probe above
  // closed one; a few tries a moment apart ride that out, and a display that never accepts
  // still fails here.
  std::unique_ptr<ge::platform::Window> window;
  for (int attempt = 0; attempt < 5 && !window; ++attempt) {
    if (attempt > 0) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    window =
        ge::platform::open_window({.title = "platform_window_test", .width = 320, .height = 200});
  }
  CHECK(window != nullptr);
  if (!window) return;
  CHECK(window->native().kind != ge::platform::NativeWindow::Kind::none);
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::Surface surface;
  CHECK(surface.create(*d, window->native()));
  int w = 0, h = 0;
  window->pixel_size(w, h);
  CHECK(w > 0 && h > 0);
  surface.configure(*d, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
  ge::gpu::PipelineSet manifest;
  const uint32_t scene = ge::gpu::add_test_scene(*d, manifest, surface.format());
  CHECK(manifest.finish(*d));
  ge::gpu::end_load(*d);

  ge::platform::InputSnapshot input;
  int presented = 0;
  const uint64_t start = ge::platform::now_ns();
  for (int frame = 0; frame < 20; ++frame) {
    ge::platform::poll_input(*window, input);
    wgpu::TextureView target = surface.acquire(*d);
    if (!target) continue;
    wgpu::CommandEncoder encoder = d->device.CreateCommandEncoder();
    ge::gpu::draw_test_scene(encoder, manifest.render(scene), target);
    wgpu::CommandBuffer commands = encoder.Finish();
    d->queue.Submit(1, &commands);
    surface.present();
    ++presented;
  }
  CHECK(ge::platform::now_ns() > start);
  CHECK(presented >= 18);  // a stale surface may cost a frame or two while it settles
  CHECK(input.width_px == w && input.height_px == h);
  CHECK(d->errors.load() == 0);
  CHECK(d->pipelines_after_load == 0);
}

TEST(the_pointer_takes_a_picture_and_gives_the_arrow_back) {
  if (!ge::platform::display_available()) {
    ge::test::skip("no display to open a window on (xvfb-run -a provides one)");
    return;
  }
  auto window =
      ge::platform::open_window({.title = "platform_window_test", .width = 320, .height = 200});
  if (!window) return;
  ge::ui::PointerArt art;
  art.picture = ge::ui::make_image(8, 16, ge::ui::hex(0xc08040));
  art.tilt = -30;
  const ge::ui::PointerPicture first = ge::ui::make_pointer(art);
  CHECK(!ge::platform::pointer_has_picture(*window));
  CHECK(ge::platform::set_pointer_picture(*window, first));
  CHECK(ge::platform::pointer_has_picture(*window));
  CHECK(ge::platform::pointer_shown(*window));
  // Hidden, it takes another and stays hidden; a picture never brings it back.
  CHECK(ge::platform::set_pointer_shown(*window, false));
  art.size = 128;
  CHECK(ge::platform::set_pointer_picture(*window, ge::ui::make_pointer(art)));
  CHECK(!ge::platform::pointer_shown(*window));
  CHECK(ge::platform::set_pointer_shown(*window, true));
  CHECK(ge::platform::pointer_has_picture(*window));
  // A picture the platform cannot take leaves the one before it.
  ge::ui::PointerPicture off = first;
  for (ge::ui::PointerSize& s : off.sizes) s.hot_x = 5000;
  CHECK(!ge::platform::set_pointer_picture(*window, off));
  CHECK(ge::platform::pointer_has_picture(*window));
  CHECK(ge::platform::set_pointer_picture(*window, {}));
  CHECK(!ge::platform::pointer_has_picture(*window));
  // Left with a picture, the window takes it along.
  CHECK(ge::platform::set_pointer_picture(*window, first));
}

TEST(the_look_leaves_the_pointer_where_it_found_it) {
  if (!ge::platform::display_available()) {
    ge::test::skip("no display to open a window on (xvfb-run -a provides one)");
    return;
  }
  auto window =
      ge::platform::open_window({.title = "platform_window_test", .width = 320, .height = 200});
  if (!window) return;
  ge::platform::InputSnapshot input;
  const auto frames = [&] {
    for (int i = 0; i < 10; ++i) {
      ge::platform::poll_input(*window, input);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  };
  ge::platform::set_window_place(*window, {.has_place = true, .x = 100, .y = 100});
  frames();
  if (!ge::platform::has_focus(*window)) {
    std::fprintf(stderr, "note: the window has no focus, so the look cannot take the mouse\n");
    return;
  }
  const auto look = [&] {
    ge::platform::set_relative_mouse(*window, true);
    frames();
    ge::platform::set_relative_mouse(*window, false);
    frames();
  };
  const auto near = [](float a, float b) { return a - b < 2 && b - a < 2; };
  float x = 0, y = 0, was_x = 0, was_y = 0;
  ge::platform::pointer_in_window(*window, was_x, was_y);
  look();
  ge::platform::pointer_in_window(*window, x, y);
  if (was_x >= 8 && was_y >= 8 && was_x < 312 && was_y < 192)
    CHECK(near(x, was_x) && near(y, was_y));
  // The window moved and grown while the look holds the mouse, as when a game covers the screen
  // after its first frames: the pointer stays where it was on the screen, not in the window.
  const float to_x = x - 40, to_y = y - 30;  // the same place, in the window to come
  int w = 0, h = 0;
  ge::platform::set_relative_mouse(*window, true);
  frames();
  ge::platform::set_window_place(
      *window, {.width = 500, .height = 300, .has_place = true, .x = 140, .y = 130});
  frames();
  ge::platform::set_relative_mouse(*window, false);
  frames();
  ge::platform::pointer_in_window(*window, x, y);
  ge::platform::window_size(*window, w, h);
  CHECK_MSG(w != 500 || to_x < 8 || to_y < 8 || (near(x, to_x) && near(y, to_y)),
            "the pointer is back at its place on the screen");
  ge::platform::set_window_place(
      *window, {.width = 320, .height = 200, .has_place = true, .x = 100, .y = 100});
  frames();
  ge::platform::pointer_in_window(*window, x, y);
  // The window put with its corner under the pointer: it comes back in the middle.
  ge::platform::set_window_place(
      *window, {.has_place = true, .x = 99 + static_cast<int>(x), .y = 99 + static_cast<int>(y)});
  frames();
  ge::platform::pointer_in_window(*window, x, y);
  if (!near(x, 1) || !near(y, 1)) return;  // a desktop that puts its windows where it likes
  look();
  ge::platform::pointer_in_window(*window, x, y);
  CHECK_MSG(near(x, 160) && near(y, 100),
            "a pointer found in a corner is given back in the middle");
}

TEST(a_screen_on_trial_leaves_a_window_the_size_it_had) {
  if (!ge::platform::display_available()) {
    ge::test::skip("no display to open a window on (xvfb-run -a provides one)");
    return;
  }
  auto window =
      ge::platform::open_window({.title = "platform_window_test", .width = 320, .height = 200});
  if (!window) return;
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  ge::platform::InputSnapshot input;
  const auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      ge::platform::poll_input(*window, input);
      ge::platform::follow_window_cvars(*window, w, nullptr, &con);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  };
  frames(5);
  CHECK(w.screen.window_width == 320 && w.screen.under == 1);
  CHECK(!w.screen.screens.empty() && w.screen.screens[0].own.width > 0);
  ge::platform::WindowDesk desk(w, con);
  using ge::ui::ScreenCover;
  desk.try_out({ScreenCover::window, 0, {400, 300, 0}});
  frames(20);
  CHECK(w.screen.window_width == 400 && w.geometry.empty());
  w.screen.until_ns = 1;  // its seconds are up
  frames(20);
  CHECK(w.screen.window_width == 320 && desk.trial_left() == 0);

  desk.try_out({ScreenCover::borderless, 0, {}});
  frames(20);
  CHECK(ge::platform::covers_screen(w) && w.fullscreen == 0);
  const uint64_t now = ge::platform::now_ns();
  CHECK(ge::platform::screen_settling(w, now));
  CHECK(!ge::platform::screen_settling(w, now + 10'000'000'000u));
  desk.keep();
  frames(5);
  CHECK(ge::platform::covers_screen(w) && w.fullscreen == 1 && w.resolution == "desktop");
  con.execute("vid_fullscreen 0");
  frames(20);
  CHECK(!ge::platform::covers_screen(w));
}
