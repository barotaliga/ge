// What shows over other players' heads (games/shooters_edge/client/hud/signs.hpp), as switches a
// game chooses to offer: nothing is on until a player asks, and a game that does not call
// `add_sign_cvar` or `add_carrier_cvar` in its own layer has no such setting at all. Both are held
// off in classic mode.
//
// ge:summary The signs over players' heads and the carrier's mark as settings a game may offer
// ge:keywords sign-switches add_sign_cvar add_carrier_cvar r_player_signs r_carrier_mark overhead
// ge:skill classic console variables
// ge:test tests/classic_sign_switches_test.cpp
#pragma once

namespace ge::console {
class Cvars;
}  // namespace ge::console

namespace ge::classic {

struct SignSwitches {
  bool signs = false;     // r_player_signs: over a player who calls out, types or went quiet
  bool carriers = false;  // r_carrier_mark: over whoever carries a flag
};

void add_sign_cvar(ge::console::Cvars& v, SignSwitches& on);
void add_carrier_cvar(ge::console::Cvars& v, SignSwitches& on);

}  // namespace ge::classic
