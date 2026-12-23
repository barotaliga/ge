// Tests: the settings of what shows over players' heads (games/shooters_edge/classic/
// sign_switches.hpp): off until asked for, there only for the game that offers them, off again for
// the next game, held off in classic mode.
//
// ge:summary Tests: r_player_signs and r_carrier_mark, offered game by game, off by default
// ge:keywords test sign_switches r_player_signs r_carrier_mark add_sign_cvar classic-mode
// ge:skill classic console testing
// ge:test tests/classic_sign_switches_test.cpp
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/sign_switches.hpp"

namespace {

namespace gc = ge::console;
namespace cc = ge::classic;

TEST(a_game_offers_the_settings_it_wants_and_they_start_off) {
  gc::Console con;
  cc::SignSwitches on;
  cc::add_carrier_cvar(con.cvars(), on);
  CHECK(con.cvars().find("r_carrier_mark") != nullptr);
  CHECK(con.cvars().find("r_player_signs") == nullptr);
  CHECK(!on.signs && !on.carriers);
  cc::add_sign_cvar(con.cvars(), on);
  con.insert("r_player_signs 1; r_carrier_mark 1");
  con.run();
  CHECK(on.signs && on.carriers);
}

TEST(classic_mode_holds_both_off) {
  gc::Console con;
  cc::SignSwitches on;
  cc::add_sign_cvar(con.cvars(), on);
  cc::add_carrier_cvar(con.cvars(), on);
  con.insert("r_player_signs 1; r_carrier_mark 1");
  con.run();
  cc::hold_classic_mode(con.cvars(), true);
  CHECK(!on.signs && !on.carriers);
  cc::hold_classic_mode(con.cvars(), false);
  CHECK(on.signs && on.carriers);
}

}  // namespace
