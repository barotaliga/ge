// The settings of what shows over other players' heads (sign_switches.hpp).
//
// ge:summary Registers r_player_signs and r_carrier_mark for a game that offers them
// ge:keywords add_sign_cvar add_carrier_cvar r_player_signs r_carrier_mark
// ge:skill classic console variables
// ge:test tests/classic_sign_switches_test.cpp
#include "shooters_edge/classic/sign_switches.hpp"

#include "console/cvar.hpp"
#include "shooters_edge/classic/classic_mode.hpp"

namespace ge::classic {

namespace con = ge::console;

void add_sign_cvar(con::Cvars& v, SignSwitches& on) {
  classic_mode(
      v.bind({.name = "r_player_signs",
              .fallback = "0",
              .flags = con::kArchive,
              .help = "Whether a sign shows over a player who calls out, types or has gone quiet.",
              .kind = con::CvarKind::boolean,
              .values = "0: none (the default); 1: over everyone but you, and yours is told to "
                        "the others",
              .related = "r_carrier_mark"},
             &on.signs),
      "0");
}

void add_carrier_cvar(con::Cvars& v, SignSwitches& on) {
  classic_mode(
      v.bind({.name = "r_carrier_mark",
              .fallback = "0",
              .flags = con::kArchive,
              .help = "Whether a picture shows over the head of whoever has a flag.",
              .kind = con::CvarKind::boolean,
              .values = "0: none (the default); 1: over every carrier but you, never through a "
                        "wall"},
             &on.carriers),
      "0");
}

}  // namespace ge::classic
