// The bars that show what a key chooses among (hud/rtcw_hud_bars.cpp).
//
// ge:summary Checks of Return to Castle Wolfenstein's weapon bar and held items' bar
// ge:keywords rtcw hud weapon-bar holdable-bar test
// ge:skill ui testing
#include <algorithm>
#include <cmath>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace {

namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
using Kind = hud::RtcwHudOp::Kind;

struct Choice {
  gc::RtcwPlayerState ps;
  hud::RtcwHudMemory m;
  hud::RtcwHudOps ops;
  bool over = false;  // another game's bar is worn

  Choice() { ps.stats[gc::kRtcwStatHealth] = 100; }
  void carry(int32_t held, int32_t uses) {
    ps.stats[gc::kRtcwStatHoldable] |= 1 << held;
    ps.holdable[held] = uses;
  }
  const hud::RtcwHudOps& at(int32_t time) {
    hud::RtcwHudInput in;
    in.player = &ps, in.memory = &m, in.time = time, in.over = over;
    ops.clear();
    hud::rtcw_hud_over(in, ops);
    return ops;
  }
};

}  // namespace

TEST(the_weapon_bar_stands_a_while_after_its_key_and_fades) {
  Choice c;
  c.m.bar = {{.at = {564, 4, 72, 38}, .weapon = gc::kRtcwWeaponMp40, .lit = true},
             {.at = {564, 52, 72, 38}, .weapon = gc::kRtcwWeaponSten, .crossed = true}};
  CHECK(c.at(5000).empty());  // no key yet
  c.m.bar_since = 5000;
  const hud::RtcwHudOps& up = c.at(5100);
  CHECK(up.size() == 3);
  CHECK(up[0].name.ends_with("_select") && up[0].side == hud::RtcwHudOp::Side::right);
  CHECK(!up[1].name.ends_with("_select") && up[2].name == "icons/noammo" && up[2].at == up[1].at);
  CHECK(up[0].tint.a == 1);
  CHECK(std::abs(c.at(6300).at(0).tint.a - 0.5F) < 0.001F);
  CHECK(c.at(6400).empty());
  c.over = true;  // these are not the weapons he holds then
  CHECK(c.at(5100).empty());
  c.over = false;
  c.ps.stats[gc::kRtcwStatHealth] = 0;
  CHECK(c.at(5100).empty());
}

TEST(the_held_items_stand_in_a_row_round_the_middle) {
  Choice c;
  c.m.held_bar_since = 5000;
  CHECK(c.at(5100).empty());
  c.carry(gc::kRtcwHoldWine, 2);
  c.carry(gc::kRtcwHoldStamina, 1);
  c.m.held = gc::kRtcwHoldStamina;
  c.m.taken = "Ammo", c.m.taken_since = 5000;
  int pictures = 0, letters = 0;
  float least = 640, frame = 0;
  for (const hud::RtcwHudOp& op : c.at(5100)) {
    (op.kind == Kind::picture ? pictures : letters)++;
    if (op.kind != Kind::picture) CHECK(op.text != "Ammo");
    if (op.name == "gfx/2d/select")
      frame = op.at.x;
    else if (op.kind == Kind::picture)
      least = std::min(least, op.at.x);
  }
  CHECK(pictures == 3 && letters == 2);  // two uses counted, and the chosen one's name
  CHECK(least == 280);
  CHECK(frame == 276 || frame == 316);
  bool named = false;
  for (const hud::RtcwHudOp& op : c.at(7000)) named = named || op.text == "Ammo";
  CHECK(named);
}
