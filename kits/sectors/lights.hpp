// LIGHTS THAT CHANGE BY THEMSELVES: a room's light between a bright and a dark value. A light holds
// no room: it runs beside whatever moves there, and beside other lights of the same room. Each
// looks at the light as it is now, so a light set by somebody else in between is joined in with.
//
//   flicker   now and then, for a length of chance: `bright_for` + (chance & bright_mask) tics
//             bright, `dark_for` + (chance & dark_mask) dark
//   blink     `bright_for` tics bright, `dark_for` dark
//   glow      down and up by `step` each tic, never touching either end
//   fire      every `bright_for` tics some steps of `step` under the bright value, by chance
//
// ge:summary Room lights that flicker, blink, glow and burn, one tic at a time
// ge:keywords light flicker blink strobe glow fire room-light step_light lightrule
// ge:skill sectors
// ge:test tests/sectors_lights_test.cpp
#pragma once

#include <cstdint>

#include "sectors/change.hpp"

namespace ge::sectors {

enum class LightRule : uint8_t { flicker, blink, glow, fire };

struct Light {
  LightRule rule = LightRule::blink;
  int room = 0;
  int bright = 255, dark = 0;
  int count = 1;  // tics to the next change; a glow has none
  int bright_for = 1, dark_for = 1;
  int bright_mask = 0, dark_mask = 0;
  int step = 0;
  bool rising = false;
};

// One tic. `chance()` gives the game's next number, 0 to 255; only a flicker and a fire take one,
// and one for each change.
template <class Chance>
void step_light(Light& l, Form& form, Changes& changes, Chance&& chance) {
  const int now = form.rooms[size_t(l.room)].light;
  const auto set = [&](int light) { set_light(form, changes, l.room, light); };
  if (l.rule == LightRule::glow) {
    const int next = l.rising ? now + l.step : now - l.step;
    if (l.rising ? next >= l.bright : next <= l.dark) {
      l.rising = !l.rising;
    } else {
      set(next);
    }
    return;
  }
  if (--l.count != 0) return;
  if (l.rule == LightRule::fire) {
    const int drop = (chance() & 3) * l.step;
    set(now - drop < l.dark ? l.dark : l.bright - drop);
    l.count = l.bright_for;
    return;
  }
  // A light at neither value turns bright under a flicker and dark under a blink.
  const bool flicker = l.rule == LightRule::flicker;
  const bool to_bright = flicker ? now != l.bright : now == l.dark;
  set(to_bright ? l.bright : l.dark);
  l.count = to_bright ? l.bright_for : l.dark_for;
  if (flicker) l.count += chance() & (to_bright ? l.bright_mask : l.dark_mask);
}

}  // namespace ge::sectors
