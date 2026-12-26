// LOOKING INTO THE OPENINGS: a player running through a map does not stare along his way. He looks
// where the space is about to open: into the side passage he is coming up to, round the corner he
// is about to turn, up at the balcony that comes into sight. So whoever stands there comes into
// sight on his screen. In 26 recorded duels between people a rival who came into sight did so
// on the screen 75 to 81 % of the time, however long ago he was last seen.
//
// THE OPENING: the places of the map (the nav's nodes, at a head's height) that a player
// `kAhead` further along his route will see and that he does not see from here, gathered by their
// direction; the direction with the most of them, the near ones counted for more, is looked into.
// One looked into is kept while no other is clearly better, so the view does not flit.
//
// ge:summary The view of a running bot: into the opening its way is about to pass, as people look
// ge:keywords openings opening_look opening_choose look-ahead corner side-passage view first-seen
// ge:keywords line-of-sight screen appear
// ge:skill shooterbots bots
// ge:test tests/shooterbots_openings_test.cpp
#pragma once

#include <array>

#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

// The directions openings are gathered by.
inline constexpr int kOpeningBins = 24;

// What opens in each direction: how much of it, and its slope (rise over run) times that.
struct OpeningBins {
  std::array<double, kOpeningBins> weight{}, slope{};
};

// The bin `yaw` degrees lies in, and a bin's middle in degrees (-180..180).
int opening_bin(double yaw);
double opening_yaw(int bin);

// The direction to look in: the bin with the most opening round it, `kept` (-1: none) held unless
// another is clearly better; -1 when too little opens anywhere.
int opening_choose(const OpeningBins& bins, int kept);

// The spot a bot at `at` (its eye at `eye`) running its route looks at on server time `t`; false
// when nothing much opens ahead. Worked out a few times a second, kept in `f.opening` between.
bool opening_look(Fighter& f, const BotView& s, int me, sh::Vec3f at, sh::Vec3f eye, double t,
                  sh::Vec3f& out);

}  // namespace ge::shooterbots
