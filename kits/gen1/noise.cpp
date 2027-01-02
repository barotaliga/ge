// The spread of a noise (noise.hpp): first to every room it comes to loud, then on from behind the
// stopping lines met on the way, faint. What a room hears does not hang on the order of the lines.
//
// ge:summary Floods rooms with a noise: loud through open lines, faint past one that stops sound
// ge:keywords noise spread flood rooms loud faint
// ge:skill gen1
// ge:test tests/gen1_noise_test.cpp
#include "gen1/noise.hpp"

namespace ge::gen1 {

void spread_noise(const Level& level, Noise& noise, int room, int maker) {
  const sectors::Form& form = level.map.form;
  noise.heard.resize(form.rooms.size(), kNone);
  noise.reached.assign(form.rooms.size(), false);
  noise.going.clear();
  noise.behind.clear();
  const auto reach = [&](int next) {
    if (noise.reached[size_t(next)]) return;
    noise.reached[size_t(next)] = true;
    noise.heard[size_t(next)] = maker;
    noise.going.push_back(next);
  };
  const auto go_on = [&](bool loud) {
    while (!noise.going.empty()) {
      const int here = noise.going.back();
      noise.going.pop_back();
      for (const int i : sectors::room_lines(form, here)) {
        const Line& line = level.line(i);
        if ((line.flags & sectors::kTwoSided) == 0 || opening_of(level, line).size().raw <= 0) {
          continue;
        }
        const int next = line.front_room == here ? line.back_room : line.front_room;
        if ((line.flags & sectors::kStopsSound) == 0) {
          reach(next);
        } else if (loud) {
          noise.behind.push_back(next);
        }
      }
    }
  };
  reach(room);
  go_on(true);
  for (const int next : noise.behind) reach(next);
  go_on(false);
}

}  // namespace ge::gen1
