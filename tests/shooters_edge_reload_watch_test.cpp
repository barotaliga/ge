// client/reload_watch.hpp: which settings a world is read with, and the one reload asked for once
// they stand still: several typed in a row, one put back, a half-typed line, a world not made.
//
// ge:summary Test: the world made again once for the settings it was read with, when they settle
// ge:keywords test reload-watch world_reads_differ r_upscaler settle one-reload
// ge:skill render classicenhance testing
#include "shooters_edge/client/reload_watch.hpp"

#include "check.hpp"

namespace cl = shooters_edge::client;
using ge::classic::look::Picture;

TEST(a_changed_upscaler_asks_once_when_it_settles) {
  Picture made, now;
  made.ce.textures = now.ce.textures = true;
  cl::ReloadWatch watch;
  CHECK(!watch.due(made, now, false, false, 10));
  now.ce.upscaler = 2;
  CHECK(!watch.due(made, now, false, false, 11));
  CHECK(!watch.due(made, now, false, false, 11.4));
  CHECK(watch.due(made, now, false, false, 11.5));
  // Not made (or not yet): never asked for again for the same settings.
  CHECK(!watch.due(made, now, false, false, 11.6));
  CHECK(!watch.due(made, now, false, false, 60));
  // Made with them, then back again: a new ask.
  made = now;
  CHECK(!watch.due(made, now, false, false, 61));
  now.ce.upscaler = 1;
  CHECK(!watch.due(made, now, false, false, 62));
  CHECK(watch.due(made, now, false, false, 62.5));
}

TEST(settings_typed_in_a_row_are_one_reload) {
  Picture made, now;
  cl::ReloadWatch watch;
  int asks = 0;
  const auto frames = [&](double from, double to, bool typing) {
    for (int i = 0; from + i / 64.0 < to; ++i)
      asks += watch.due(made, now, false, typing, from + i / 64.0) ? 1 : 0;
  };
  now.ce.textures = !now.ce.textures;
  frames(1, 1.25, false);
  frames(1.25, 5, true);  // the next line, typed slowly
  now.ce.rebake = !now.ce.rebake;
  frames(5, 5.25, false);
  frames(5.25, 9, true);
  now.bloom = 0.5;
  CHECK(asks == 0);
  frames(9, 20, false);
  CHECK(asks == 1);
}

TEST(a_setting_put_back_in_time_asks_nothing) {
  Picture made, now;
  cl::ReloadWatch watch;
  now.ce.models = !now.ce.models;
  CHECK(!watch.due(made, now, false, false, 1));
  now.ce.models = made.ce.models;
  CHECK(!watch.due(made, now, false, false, 1.25));
  CHECK(!watch.due(made, now, false, false, 5));
}

TEST(only_what_a_world_is_read_with_counts) {
  Picture made, now;
  now.fx_glow = made.fx_glow + 1;  // read every frame
  CHECK(!cl::world_reads_differ(made, now, true));
  made.ce.textures = now.ce.textures = false;
  now.ce.upscaler = made.ce.upscaler + 1;  // moot with the enhanced textures off
  CHECK(!cl::world_reads_differ(made, now, false));
  now.ce.flames = !made.ce.flames;  // read with a 46 map's materials alone
  CHECK(!cl::world_reads_differ(made, now, false) && cl::world_reads_differ(made, now, true));
}
