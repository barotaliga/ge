// A small figure's animation files, for the tests of bodies that play them.
//
// ge:summary Test fixture: a Return to Castle Wolfenstein figure's animation table and script
// ge:keywords rtcw fixture figure wolfanim animation body-anims
// ge:skill shooter testing
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_body_anims.hpp"

namespace rtcw_figure {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

// The clips' places in the table.
enum Clip : uint8_t {
  kStand,
  kStroll,
  kFlinch,              // 400 ms
  kStagger,             // 1100 ms
  kFallBack,            // killed from the front
  kFallAhead,           // killed from behind
  kSalute,              // 600 ms
  kRiseUp,              // 1600 ms
  kStartle,             // its mood turned: 500 ms
  kKickOut,             // 900 ms
  kTumble,              // 1300 ms
  kSwings,              // `attack1` to `attack5`, 1500 ms each
  kBoot = kSwings + 5,  // `kick`: 700 ms
  kJet,                 // `both_attack1`: 4000 ms
  kLeap,                // `legs_extra3`: 500 ms
  kLand,                // `legs_extra4`: 1450 ms
  kDig,                 // `legs_extra5`: 2100 ms
  kStomp,               // `attack7`: 2000 ms
  kSideSlash,           // `attack8`: 1600 ms
  kLunge,               // `attack9`: 2150 ms
  kPlunge               // 1900 ms
};

// Every figure's files are these, except that of `nobody`, which has none; `acrobat` rolls
// and, crouched, dives, and `beast<n>` fires with its swing `attack<n>`.
inline bool read(void*, const std::string& path, std::string& text) {
  if (path.find("nobody") != std::string::npos || path.find("wolfanim") == std::string::npos)
    return false;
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
tumble 170 25 0 20 0 0 50
attack1 200 29 0 20 0 0 50
attack2 230 29 0 20 0 0 50
attack3 260 29 0 20 0 0 50
attack4 290 29 0 20 0 0 50
attack5 320 29 0 20 0 0 50
kick 350 13 0 20 0 0 50
both_attack1 370 79 0 20 0 0 50
legs_extra3 450 9 0 20 0 0 50
legs_extra4 460 28 0 20 0 0 50
legs_extra5 490 41 0 20 0 0 50
attack7 540 39 0 20 0 0 50
attack8 580 31 0 20 0 0 50
attack9 620 42 0 20 0 0 50
plunge 670 37 0 20 0 0 50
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
  if (!table && path.find("acrobat") != std::string::npos)
    text += R"(roll
{
  default
  {
    both tumble
  }
}
dive
{
  crouching
  {
    both plunge
  }
}
)";
  if (const size_t beast = path.find("beast"); !table && beast != std::string::npos)
    text += std::string("fireweapon\n{\n  default\n  {\n    both attack") + path[beast + 5] +
            "\n  }\n}\n";
  return true;
}

inline sv::RtcwAnimFiles files() { return {nullptr, &read}; }

// The clip a part plays.
inline int32_t clip(int32_t anim) { return anim & (gc::kRtcwAnimToggle - 1); }

}  // namespace rtcw_figure
