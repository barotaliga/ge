// A small figure's animation files, for the tests of bodies that play them.
//
// ge:summary Test fixture: a Return to Castle Wolfenstein figure's animation table and script
// ge:keywords rtcw fixture figure wolfanim animation body-anims
// ge:skill shooter testing
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/rtcw/server/rtcw_body_anims.hpp"

namespace rtcw_figure {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

// The clips' places in the table.
enum Clip : uint8_t {
  kStand,
  kStroll,
  kFlinch,     // 400 ms
  kStagger,    // 1100 ms
  kFallBack,   // killed from the front
  kFallAhead,  // killed from behind
  kSalute,     // 600 ms
  kRiseUp,     // 1600 ms
  kStartle,    // its mood turned: 500 ms
  kKickOut     // 900 ms
};

// Every figure's files are these, except that of `nobody`, which has none.
inline bool read(void*, const std::string& path, std::string& text) {
  if (path.find("nobody") != std::string::npos) return false;
  const bool table = path.ends_with(".cfg");
  text = table ? R"(VERSION 2
SKELETAL
STARTANIMS
stand 0 10 10 20 0
stroll 10 10 10 20 100
flinch 20 7 0 20 0 0 10
stagger 30 21 0 20 0 0 20
fallback 60 9 0 20 0 0 99
fallahead 70 9 0 20 0 0 99
salute 80 11 0 20 0 0 50
riseup 100 31 0 20 0 0 50
startle 140 9 0 20 0 0 5
kickout 150 17 0 20 0 0 50
ENDANIMS
)"
               : R"(ANIMATIONS
STATE RELAXED
{
  idle
  {
    default
    {
      both stand
    }
  }
  walk
  {
    default
    {
      both stroll
    }
  }
}
STATECHANGES
statechange relaxed combat
{
  default
  {
    both startle
  }
}
EVENTS
pain
{
  stunned
  {
    both stagger
  }
  impact_point head
  {
    torso flinch
  }
  default
  {
    both flinch sound ouch
  }
}
death
{
  enemy_position behind
  {
    both fallahead
  }
  default
  {
    both fallback
  }
}
revive
{
  default
  {
    both riseup
  }
}
kickgrenade
{
  default
  {
    both kickout
  }
}
)";
  return true;
}

inline sv::RtcwAnimFiles files() { return {nullptr, &read}; }

// The clip a part plays.
inline int32_t clip(int32_t anim) { return anim & (gc::kRtcwAnimToggle - 1); }

}  // namespace rtcw_figure
