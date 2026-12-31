// RETURN TO CASTLE WOLFENSTEIN'S FOG OVER THE WHOLE VIEW: which fog a view stands in, and how one
// turns into the next. What it looks like is the picture draw's.
//
//   RtcwFogFade fade;                                       // one a view
//   fade.turn(rtcw_read_fog(words, release), map, now_ms);  // the server's words changed
//   const RtcwFog& fog = fade.at(now_ms);                   // each frame
//
// A FOG is by distance (none at `start`, whole at `end`: nothing past the end is seen, so the sky
// is not drawn, the view is cleared to the fog's colour and may be cut off there) or by density
// (thicker with every unit, never quite whole, the sky still drawn in the sky's own fog).
//
// Where one comes from:
// - **The map**: its sky's material names one (`rtcw_map_fog`), in force from the level's start.
// - **The water** (`rtcw_water_fog`), single player only: while the player's eyes are under.
// - **The map's fog changers** (`rtcw_target_fog`), always by distance, when something fires them.
// The server says the last one asked for as seven words: near, far, density, red, green, blue and
// the milliseconds it takes to turn into it. Words with no far distance are "no fog" in single
// player; a far distance of nothing is "back to the map's own" in multiplayer, where the map's fog
// is each client's to know and is never sent.
//
// A turn starts from the fog now seen and moves its distances and colour evenly. A fog by distance
// never blends into one by density: that turn, one from no fog, and one to no fog, happen at once.
//
// ge:summary Return to Castle Wolfenstein's view fog: the map's, the water's, the server's, fades
// ge:keywords rtcw rtcw_fog fog distance-fog density-fog fog-fade fogvars waterfogvars target_fog
// ge:keywords underwater-fog fog-words rtcw_read_fog rtcw_map_fog
// ge:skill classic render
// ge:test tests/rtcw_fog_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

struct RtcwFog {
  bool on = false;
  bool by_distance = false;
  bool clears = false;  // the view is cleared to the colour before it is drawn
  float start = 0;
  float end = 0;
  float density = 0;  // of a fog by density; 1 of one by distance
  float colour[3] = {};
};

// What a view is asked to turn into.
struct RtcwFogTurn {
  enum class To : uint8_t { kFog, kNone, kMap };
  To to = To::kNone;
  RtcwFog fog;  // with kFog
  int32_t ms = 0;
};

// A fog a material names, as the material reader hands it over: its one number is the far distance
// (`by_distance`) or the density. A material that names none gives kNone.
struct RtcwNamedFog {
  bool set = false;
  bool by_distance = false;
  float value = 0;
  float colour[3] = {};
};

RtcwFogTurn rtcw_map_fog(const RtcwNamedFog& named);
// The water's, taken on over a fifth of a second. A density of nothing leaves the fog as it is:
// `changes` is then false.
RtcwFogTurn rtcw_water_fog(const RtcwNamedFog& named, bool& changes);

// A map's fog changer, from its keys.
struct RtcwTargetFog {
  float start = 1;
  float distance = 0;
  float colour[3] = {};
  int32_t ms = 0;
};
// The keys (`distance`, `near`, `time`) as the map writes them, "" for one it lacks. Multiplayer
// reads no `near`, and a changer that names no `time` there turns at once, where single player
// takes half a second.
RtcwTargetFog rtcw_target_fog(RtcwRelease release, std::string_view distance,
                              std::string_view start, std::string_view time,
                              const float (&colour)[3]);

// The seven words, and back.
std::string rtcw_fog_words(const RtcwFogTurn& turn);
std::string rtcw_fog_words(const RtcwTargetFog& target);
RtcwFogTurn rtcw_read_fog(std::string_view words, RtcwRelease release);

// The fog a view stands in.
class RtcwFogFade {
 public:
  // `map` is the map's own fog, for a turn back to it. A turn to a fog that is none at all (both
  // its distances nothing) is not taken.
  void turn(const RtcwFogTurn& turn, const RtcwFog& map, int32_t now_ms);
  const RtcwFog& at(int32_t now_ms);

 private:
  RtcwFog from_, to_, now_;
  int32_t begun_ = 0;
  int32_t until_ = 0;
  bool turning_ = false;
};

}  // namespace ge::classic
