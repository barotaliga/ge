// THE CLOAK'S TIMES: how far an unseen player's held weapon has turned to clear glass
// (render/viewmodel.hpp's `HeldDraw::cloak`), stepped once a display frame from two facts a game
// has: whether the power is on, and how long is left of it.
//
// - ON it sweeps in over `on_s`, OFF it sweeps back over `off_s`, from wherever it stands, so a
//   power taken again while it leaves does not jump. A game sets `share` itself where nothing was
//   seen to change: a player joined, a demo jumped, a save loaded.
// - THE LAST SECONDS it falters, more and more until it goes: `falter` rises from 0 at `warn_s`
// left
//   to 1 at the end. A game that is not told what is left passes a time below 0: no falter.
// Presentation only: nothing here is the simulation's.
//
// ge:summary How far a cloaked held weapon has turned to glass: the sweep on, off, the falter
// ge:keywords viewmodel cloak invisible invisibility unseen sweep falter flicker step_cloak
// ge:keywords powerup time-left
// ge:skill render
// ge:test tests/viewmodel_cloak_test.cpp
#pragma once

#include <algorithm>

namespace ge::viewmodel {

struct CloakTimes {
  double on_s = 0.55;   // the sweep as the power is taken
  double off_s = 0.4;   // and as it ends
  double warn_s = 3.0;  // left of the power when it begins to falter
};

struct Cloak {
  float share = 0;   // HeldDraw::cloak
  float falter = 0;  // HeldDraw::cloak_falter
};

// `left_s`: seconds left of the power (below 0: not known); `dt`: since the last call, s.
inline void step_cloak(Cloak& c, bool on, double left_s, double dt, const CloakTimes& t = {}) {
  const double way = on ? t.on_s : t.off_s;
  const double step = way > 0 ? std::max(dt, 0.0) / way : 1.0;
  c.share = static_cast<float>(std::clamp(c.share + (on ? step : -step), 0.0, 1.0));
  const bool warned = on && left_s >= 0 && left_s < t.warn_s;
  c.falter = warned ? static_cast<float>(1 - left_s / t.warn_s) : 0.0f;
}

}  // namespace ge::viewmodel
