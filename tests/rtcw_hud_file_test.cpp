// Return to Castle Wolfenstein's HUD file (rtcw_hud_file.hpp): a small HUD of our own read, its
// items drawn from a player's state where the file says, in its colours, held to a screen's sides.
//
// ge:summary Tests: Return to Castle Wolfenstein's HUD file read and turned into the HUD's list
// ge:keywords rtcw hud rtcw_hud_file hud-file ownerdraw colour-range side test
// ge:skill ui testing
#include "shooters_edge/games/rtcw/hud/rtcw_hud_file.hpp"

#include <cmath>
#include <string>
#include <utility>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
using hud::RtcwHudOp;
using Kind = RtcwHudOp::Kind;
using Side = RtcwHudOp::Side;

namespace {

constexpr const char* kList = "{ loadMenu { \"ui/one.menu\" } }";
constexpr const char* kHud = R"({
  menuDef {
    name "left" visible 1 rect 40 440 100 32
    itemDef { rect 5 0 32 32 visible 1 ownerdraw 4 textscale .5 textstyle 6 forecolor 1 1 1 1
              addColorRange 10 999 .5 .5 .25 1  addColorRange -999 10 1 0 0 1 }
  }
  menuDef {
    name "right" visible 1 rect 510 410 114 65
    itemDef { rect 90 3 34 0 visible 1 ownerdraw 6 ownerdrawflag 0x200000 textscale .5
              forecolor 1 1 1 1 }
    itemDef { rect 0 0 10 10 visible 1 style 1 backcolor .1 .2 .3 .4 }
  }
})";

struct Game {
  hud::RtcwHudFile file;
  gc::RtcwPlayerState ps;
  hud::RtcwHudMemory m;
  hud::RtcwHudInput in;
  std::string why;
  bool read(const std::string& text) {
    return hud::read_rtcw_hud(
        [&text](const std::string& path, std::string& out) {
          if (path == hud::kRtcwHudList) out = kList;
          if (path == "ui/one.menu") out = text;
          return path == hud::kRtcwHudList || path == "ui/one.menu";
        },
        file, &why);
  }
  Game() {
    ps.stats[gc::kRtcwStatHealth] = 100;
    ps.weapon = m.chosen = gc::kRtcwWeaponMp40;
    ps.ammo[gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40)] = 64;
    in.time = 10000;
    in.on.crosshair = 0;
    in.width = [](std::string_view t, int32_t, float) { return float(t.size()) * 8; };
  }
  hud::RtcwHudOps ops() {
    in.player = &ps, in.memory = &m;
    hud::RtcwHudOps out;
    hud::rtcw_hud_ops(file, in, out);
    return out;
  }
};

const RtcwHudOp* line(const hud::RtcwHudOps& ops, const std::string& text) {
  for (const RtcwHudOp& op : ops)
    if (op.kind == Kind::line && op.text == text) return &op;
  return nullptr;
}
bool near(float a, float b) { return std::abs(a - b) < 0.001F; }

}  // namespace

TEST(an_item_stands_where_the_file_says_in_its_ranges_colour) {
  Game g;
  CHECK(g.read(kHud));
  const hud::RtcwHudOps ops = g.ops();
  const RtcwHudOp* health = line(ops, "100");
  CHECK(health != nullptr);
  if (health == nullptr) return;
  // Three letters of 8 centred on 45..77; the foot on the rectangle's lower edge.
  CHECK(near(health->at.x, 49) && near(health->at.y, 472));
  CHECK(health->tint.r == 0.5F && health->shadow == 2 && health->side == Side::left);
  CHECK(near(health->tint.a, 0.64F));  // the HUD's 0.8 lies on it twice
  g.ps.stats[gc::kRtcwStatHealth] = 9;
  const hud::RtcwHudOps hurt = g.ops();
  const RtcwHudOp* red = line(hurt, "9");
  CHECK(red != nullptr && red->tint.g == 0);
}

TEST(a_side_is_the_whole_menus) {
  Game g;
  CHECK(g.read(kHud));
  int fills = 0;
  for (const RtcwHudOp& op : g.ops()) {
    if (op.kind != Kind::fill) continue;
    ++fills;
    CHECK(op.side == Side::right && op.at.x == 510 && op.tint.a == 0.4F);
  }
  CHECK(fills == 1);
}

TEST(an_items_condition_hides_it) {
  Game g;
  CHECK(g.read(kHud));
  CHECK(line(g.ops(), "64") != nullptr);
  g.m.binoculars = true;
  CHECK(line(g.ops(), "64") == nullptr);
}

TEST(the_dead_have_no_items) {
  Game g;
  CHECK(g.read(kHud));
  g.ps.stats[gc::kRtcwStatHealth] = 0;
  CHECK(line(g.ops(), "0") == nullptr);
}

TEST(a_hud_that_does_not_read_says_why) {
  Game g;
  CHECK(!g.read("{ menuDef { rect one } }"));
  CHECK(!g.why.empty());
}

TEST(a_bar_at_the_edge_leaves_the_corners_to_another_games_bar) {
  Game g;
  CHECK(g.read(R"({ menuDef { name "left" visible 1 rect 4 390 12 80
    itemDef { rect 0 0 12 80 visible 1 style 1 backcolor .1 .2 .3 .4 }
    itemDef { rect 60 0 12 80 visible 1 style 1 backcolor .1 .2 .3 .4 } } })"));
  const auto tops = [&g] {
    hud::RtcwHudOps ops = g.ops();
    std::erase_if(ops, [](const RtcwHudOp& op) { return op.kind != Kind::fill; });
    return ops.size() < 2 ? std::pair(0.0F, 0.0F) : std::pair(ops[0].at.y, ops[1].at.y);
  };
  CHECK(tops() == std::pair(390.0F, 390.0F));
  g.in.over = true;
  CHECK(tops() == std::pair(390.0F, 390.0F));
  g.in.over_corners = true;
  CHECK(tops().first < 300 && tops().second == 390);
  g.in.tires = false;  // only the other one is left
  CHECK(tops() == std::pair(0.0F, 0.0F));
}
