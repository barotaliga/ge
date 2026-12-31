// Return to Castle Wolfenstein's HUD: what each item its file names shows from a player's state,
// the conditions, the crosshair and the scopes' boards, the messages, and what covers the view.
//
// ge:summary Tests: Return to Castle Wolfenstein's HUD items, crosshair, scopes, messages, fades
// ge:keywords rtcw hud ammo clip akimbo stamina hint crosshair scope centre-print fade fire test
// ge:skill ui testing
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
using hud::RtcwHudItemKind;
using hud::RtcwHudOp;
using Kind = hud::RtcwHudOp::Kind;

bool near(float a, float b) { return std::abs(a - b) < 0.001F; }

// A healthy player with an MP40, at 10 s on the clock; each letter 10 wide at scale 1.
struct Seen {
  gc::RtcwPlayerState ps;
  hud::RtcwHudMemory m;
  hud::RtcwHudInput in;
  hud::RtcwHudOps ops;

  Seen() {
    ps.stats[gc::kRtcwStatHealth] = 100;
    hold(gc::kRtcwWeaponMp40);
    in.time = 10000;
    in.on.alpha = 1;
    in.width = [](std::string_view t, int32_t, float scale) {
      return float(t.size()) * 10 * scale;
    };
  }
  void hold(int32_t weapon) { ps.weapon = m.chosen = weapon; }
  void bind() { in.player = &ps, in.memory = &m; }
  const hud::RtcwHudOps& item(RtcwHudItemKind kind, hud::RtcwRect at, int32_t align = 0) {
    bind();
    ops.clear();
    hud::RtcwHudItem it;
    it.number = int32_t(kind);
    it.at = at;
    it.align = align;
    it.scale = 0.5F;
    hud::rtcw_hud_item(in, it, ops);
    return ops;
  }
  const hud::RtcwHudOps& under() {
    bind();
    ops.clear();
    hud::rtcw_hud_under(in, ops);
    return ops;
  }
  const hud::RtcwHudOps& over() {
    bind();
    ops.clear();
    hud::rtcw_hud_over(in, ops);
    return ops;
  }
  bool shown(uint32_t conditions) {
    bind();
    return hud::rtcw_hud_shown(in, conditions);
  }
  float value(RtcwHudItemKind kind, bool share) {
    bind();
    return hud::rtcw_hud_value(in, int32_t(kind), share);
  }
};

constexpr hud::RtcwRect kBox{100, 200, 80, 40};

}  // namespace

TEST(health_stands_centred_on_the_foot_of_its_box) {
  Seen s;
  const auto& ops = s.item(RtcwHudItemKind::kHealth, kBox);
  CHECK(ops.size() == 1 && ops[0].kind == Kind::line && ops[0].text == "100");
  CHECK(near(ops[0].at.x, 100 + (80 - 15) / 2.0F) && near(ops[0].at.y, 240));
}

TEST(rounds_carried_and_in_the_clip) {
  Seen s;
  s.ps.ammo[gc::kRtcwWeaponLuger] = 90;  // the 9 mm weapons share their rounds
  s.ps.ammo_clip[gc::kRtcwWeaponMp40] = 8;
  CHECK(s.item(RtcwHudItemKind::kAmmo, kBox).at(0).text == "90");
  CHECK(s.item(RtcwHudItemKind::kClip, kBox).at(0).text == "8");
  CHECK(near(s.value(RtcwHudItemKind::kClip, true),
             8.0F / float(gc::rtcw_sp_weapon(gc::kRtcwWeaponMp40).clip_most)));
  CHECK(near(s.value(RtcwHudItemKind::kAmmo, false), 90));
  s.hold(gc::kRtcwWeaponKnife);
  CHECK(s.item(RtcwHudItemKind::kClip, kBox).empty());
  s.hold(gc::kRtcwWeaponTesla);  // all it has is in the clip
  CHECK(s.item(RtcwHudItemKind::kAmmo, kBox).empty());
  CHECK(s.item(RtcwHudItemKind::kClip, kBox).size() == 1);
}

TEST(two_pistols_count_apart) {
  Seen s;
  s.in.on.alpha = 0.5F;
  s.hold(gc::kRtcwWeaponAkimbo);
  s.ps.ammo_clip[gc::kRtcwWeaponColt] = 7;
  s.ps.ammo_clip[gc::rtcw_sp_clip_slot(gc::kRtcwWeaponAkimbo)] = 3;
  const auto& ops = s.item(RtcwHudItemKind::kClip, kBox);
  CHECK(ops.size() == 2 && ops[0].text == "7" && ops[1].text == "3 /");
  CHECK(ops[1].at.x < ops[0].at.x);
  CHECK(near(ops[0].tint.a, 0.5F) && near(ops[1].tint.a, 0.25F));
}

TEST(a_weapons_icon_fits_its_box_and_swells_with_the_fuse) {
  Seen s;
  CHECK((s.item(RtcwHudItemKind::kWeaponIcon, kBox, 1).at(0).at == kBox));
  s.hold(gc::kRtcwWeaponLuger);  // half as wide, in the middle
  CHECK(
      (s.item(RtcwHudItemKind::kWeaponIcon, kBox, 1).at(0).at == hud::RtcwRect{120, 200, 40, 40}));
  s.hold(gc::kRtcwWeaponGrenadeLauncher);
  s.ps.grenade_time_left = 2500;
  const auto& ops = s.item(RtcwHudItemKind::kWeaponIcon, kBox, 1);
  CHECK(near(ops.at(0).at.w, 45) && near(ops[0].at.x, 117.5F));
}

TEST(the_bars_fill_from_their_own_ends) {
  Seen s;
  s.ps.sprint_time = 5000;
  const hud::RtcwRect tall{10, 400, 8, 68};
  CHECK((s.item(RtcwHudItemKind::kStamina, tall).at(0).at == hud::RtcwRect{10, 451, 8, 17}));
  CHECK(near(s.value(RtcwHudItemKind::kStamina, true), 0.25F));
  s.ps.powerups[gc::kRtcwPowerNofatigue] = 60000;
  CHECK(s.item(RtcwHudItemKind::kStamina, tall).size() == 2);
  CHECK(s.item(RtcwHudItemKind::kHeat, kBox, 1).empty());
  s.ps.weapon_heat = 255;
  const auto& heat = s.item(RtcwHudItemKind::kHeat, kBox, 1);
  CHECK(heat.size() == 2 && (heat[0].at == kBox));
  CHECK((heat[1].at == hud::RtcwRect{102, 202, 76, 36}) && near(heat[1].tint.a, 0.5F));
  s.ps.aim_spread = 255;
  CHECK(s.item(RtcwHudItemKind::kSteadiness, tall).empty());  // through a scope only
  s.hold(gc::kRtcwWeaponSniperrifle);
  CHECK(near(s.item(RtcwHudItemKind::kSteadiness, tall).at(0).tint.r, 1));
}

TEST(a_hint_stays_a_while_after_the_eye_leaves) {
  Seen s;
  s.in.on.hints = 4;
  s.ps.cursor_hint = int32_t(gc::RtcwHint::kExitFar);
  s.ps.cursor_hint_value = 51;
  hud::rtcw_hud_watch(s.ps, s.in.time, s.m);
  const auto& now = s.item(RtcwHudItemKind::kHint, kBox);
  CHECK(now.size() == 2 && now[0].name == "gfx/2d/exitHint" && near(now[1].at.w, 16));
  CHECK(near(now[1].tint.b, 1));
  s.ps.cursor_hint = 0;
  s.in.time += 400;
  hud::rtcw_hud_watch(s.ps, s.in.time, s.m);
  const auto& later = s.item(RtcwHudItemKind::kHint, kBox);
  CHECK(later.size() == 1 && near(later[0].tint.a, 0.5F));
  s.in.time += 100;
  CHECK(s.item(RtcwHudItemKind::kHint, kBox).empty());
}

TEST(a_chair_needs_a_free_hand) {
  Seen s;
  s.m.hint = gc::RtcwHint::kChair;
  s.m.hint_since = s.in.time;
  CHECK(s.item(RtcwHudItemKind::kHint, kBox).at(0).name == "gfx/2d/notUsableHint");
  s.hold(gc::kRtcwWeaponLuger);
  CHECK(s.item(RtcwHudItemKind::kHint, kBox).at(0).name == "gfx/2d/chairHint");
}

TEST(the_bottle_empties) {
  Seen s;
  s.m.held = gc::kRtcwHoldWine;
  const char* names[] = {"", "icons/wine3", "icons/wine2", "icons/wine", "icons/wine"};
  for (int uses = 1; uses <= 4; ++uses) {
    s.ps.holdable[gc::kRtcwHoldWine] = uses;
    CHECK(s.item(RtcwHudItemKind::kHeld, kBox).at(0).name == names[uses]);
  }
}

TEST(items_hide_in_the_views_they_name) {
  Seen s;
  CHECK(s.shown(hud::kRtcwHideBinoculars));
  CHECK(!s.shown(hud::kRtcwHideBinoculars | hud::kRtcwHideClear));
  s.m.binoculars = true;
  CHECK(!s.shown(hud::kRtcwHideBinoculars));
  CHECK(s.shown(hud::kRtcwHideSniper));
  CHECK(s.shown(hud::kRtcwShowAlone) && !s.shown(hud::kRtcwShowTeamGame));
  CHECK(!s.shown(hud::kRtcwShowHurt));
  s.ps.stats[gc::kRtcwStatHealth] = 24;
  CHECK(s.shown(hud::kRtcwShowHurt) && !s.shown(hud::kRtcwShowWell));
}

TEST(the_crosshair_opens_as_the_aim_strays) {
  Seen s;
  const auto& still = s.under();
  CHECK(still.size() == 1 && still[0].name == "gfx/2d/crosshaire" && near(still[0].at.w, 24));
  s.ps.aim_spread = 255;
  CHECK(near(s.under().at(0).at.w, 72) && near(s.ops[0].at.x, 284));
  s.ps.stats[gc::kRtcwStatHealth] = 45;
  CHECK(near(s.under().at(0).tint.g, 0.5F) && near(s.ops[0].tint.b, 0));
  s.ps.lean = 5;
  CHECK(s.under().empty());
  s.ps.lean = 0;
  s.ps.cursor_hint = int32_t(gc::RtcwHint::kFriend);
  CHECK(s.under().at(0).name == "gfx/2d/friendlycross");
  s.ps.cursor_hint = int32_t(gc::RtcwHint::kExit);
  CHECK(s.under().empty());
}

TEST(another_games_mark_stands_still_at_its_own_size) {
  Seen s;
  const hud::RtcwLentMark mark{.name = "lent", .w = 8, .h = 6};
  s.in.mark = &mark;
  s.ps.aim_spread = 255;
  CHECK(s.under().size() == 1 && s.ops[0].name == "lent" && s.ops[0].square);
  CHECK((s.ops[0].at == hud::RtcwRect{316, 237, 8, 6}));
  s.in.on.crosshair_size *= 2;
  CHECK((s.under().at(0).at == hud::RtcwRect{312, 234, 16, 12}));
  s.ps.cursor_hint = int32_t(gc::RtcwHint::kFriend);
  CHECK(s.under().at(0).name == "gfx/2d/friendlycross");
}

TEST(a_shared_style_stands_where_the_games_mark_would) {
  Seen s;
  const hud::RtcwLentMark mark{.name = "lent", .w = 8, .h = 6};
  s.in.mark = &mark;
  s.in.on.crosshair_styled = true;
  s.ps.aim_spread = 255;  // it does not open
  CHECK(s.under().size() == 1 && s.ops[0].name == hud::kRtcwStyledMark && s.ops[0].square);
  CHECK((s.ops[0].at == hud::RtcwRect{308, 228, 24, 24}));
  s.ps.stats[gc::kRtcwStatHealth] = 45;
  CHECK(near(s.under().at(0).tint.g, 0.5F));
  s.ps.cursor_hint = int32_t(gc::RtcwHint::kFriend);
  CHECK(s.under().at(0).name == "gfx/2d/friendlycross");
  s.ps.cursor_hint = 0;
  s.in.on.crosshair = 0;
  CHECK(s.under().empty());
  s.in.on.crosshair = 4;
  const auto styled = [&] {
    s.under();
    return std::count_if(s.ops.begin(), s.ops.end(),
                         [](const hud::RtcwHudOp& op) { return op.name == hud::kRtcwStyledMark; });
  };
  CHECK(styled() == 1);
  s.hold(gc::kRtcwWeaponSniperrifle);
  CHECK(styled() == 0);
  s.hold(gc::kRtcwWeaponMp40);
  s.m.binoculars = true;
  CHECK(styled() == 0);
  s.m.binoculars = false;
  s.ps.entity_flags = gc::kRtcwFlagMountedGun;
  CHECK(styled() == 0);
}

TEST(what_is_aimed_with_picks_the_mark) {
  Seen s;
  s.hold(gc::kRtcwWeaponKnife);
  CHECK(s.under().size() == 1 && s.ops[0].kind == Kind::fill && near(s.ops[0].at.w, 2));
  s.hold(gc::kRtcwWeaponMauser);
  CHECK(s.under().size() == 1);
  s.ps.weapons[0] = 1 << gc::kRtcwWeaponSniperrifle;
  CHECK(s.under().empty());
  s.hold(gc::kRtcwWeaponSniperrifle);
  CHECK(s.under().size() == 2 + 4 + 4);  // the sides, the board's quarters, the hairs
  CHECK(s.ops[5].flip_x && s.ops[5].flip_y && near(s.ops[5].at.x, 320));
  s.hold(gc::kRtcwWeaponSnooperscope);
  CHECK(s.under().size() == 2 + 1 + 10);  // the cross, six rungs, two posts
  CHECK((s.ops[3].at == hud::RtcwRect{140, 239, 360, 1}));
  s.hold(gc::kRtcwWeaponMp40);
  s.m.binoculars = true;
  CHECK(s.under().at(0).name == "gfx/misc/binocsimple_quarter");
  s.ps.entity_flags = gc::kRtcwFlagMountedGun;
  CHECK(s.under().size() == 3);
}

TEST(raising_a_scope_starts_dark) {
  Seen s;
  s.m.zoom_since = s.in.time - 150;
  CHECK(s.under().size() == 2 && near(s.ops[0].tint.a, 0.5F));
  s.m.zoom_ms = 900;
  s.hold(gc::kRtcwWeaponSnooperscope);
  CHECK(near(s.under().at(0).tint.r, 0.7F) && s.ops[0].tint.a > 0.8F);
}

TEST(a_centred_message_breaks_its_lines) {
  Seen s;
  s.m.centre = "one\\ntwo ^1red\nthree";
  s.m.centre_since = s.in.time;
  s.m.centre_y = 360;
  s.m.centre_cell = 8;
  const auto& ops = s.over();
  CHECK(ops.size() == 3 && ops[0].text == "one" && ops[1].text == "two ^1red");
  CHECK(near(ops[0].at.y, 336) && near(ops[1].at.y, 352) && near(ops[0].at.h, 12));
  CHECK(near(ops[1].at.x, 320 - 7 * 4));  // the colour's two characters take no room
  s.in.time += 3000;
  CHECK(s.over().empty());
}

TEST(an_objectives_message_has_a_board) {
  Seen s;
  s.m.objective = "ab\nabcd";
  s.m.objective_since = s.in.time;
  const auto& ops = s.over();
  CHECK(ops.size() == 1 + 4 + 2);
  CHECK((ops[0].at == hud::RtcwRect{8, 47, 36, 18}));
}

TEST(the_dynamite_counts_five_for_one) {
  Seen s;
  s.hold(gc::kRtcwWeaponDynamite);
  s.ps.grenade_time_left = 4500;
  CHECK(s.over().at(0).text == "Timer: 25" && near(s.ops[0].tint.g, 0.5F));
  s.ps.grenade_time_left = 150;
  CHECK(s.over().at(0).text == "Timer: 5" && near(s.ops[0].tint.a, 0.5F));
}

TEST(a_scripts_fade_goes_at_its_own_rate) {
  hud::RtcwHudMemory m;
  m.fade_to = 0.5F;
  m.fade_since = 1000;
  m.fade_ms = 1000;
  CHECK(near(hud::rtcw_hud_fade(m, 1250), 0.25F));
  CHECK(near(hud::rtcw_hud_fade(m, 1750), 0.5F));
  CHECK(near(hud::rtcw_hud_fade(m, 9000), 0.5F));
  m.fade_from = 1, m.fade_to = 0;
  CHECK(near(hud::rtcw_hud_fade(m, 1250), 0.75F) && near(hud::rtcw_hud_fade(m, 2000), 0));
}

TEST(while_a_camera_is_watched_only_the_cover_is_drawn) {
  Seen s;
  s.in.camera = true;
  s.m.taken = "Luger", s.m.taken_since = s.in.time;
  s.m.hurt_until = s.in.time + 250, s.m.hurt_pitch = -10;
  s.m.fade_to = 1;
  CHECK(s.under().empty());
  const auto& ops = s.over();
  CHECK(ops.size() == 2 && near(ops[0].tint.a, 0.7F) && near(ops[1].tint.a, 1));
  CHECK(!hud::rtcw_hud_items_up(s.in));
}

TEST(fire_covers_the_view_for_a_second) {
  Seen s;
  s.ps.fire_start = s.in.time;
  s.m.unburnt_since = s.in.time - 100;
  CHECK(s.over().size() == 1 && s.ops[0].name.starts_with("viewFlashFire"));
  CHECK(near(s.ops[0].tint.a, 0.1F));
  s.in.time += 1000;
  CHECK(s.over().empty());
}

TEST(a_worn_weapon_shows_one_count_and_its_own_icon) {
  Seen s;
  s.ps.ammo[gc::kRtcwWeaponLuger] = 90;
  s.ps.ammo_clip[gc::kRtcwWeaponMp40] = 8;
  hud::RtcwHudWorn worn{.rounds = 98, .icon = "worn:gfx.wad:inv_gun"};
  s.in.worn = &worn;
  CHECK(s.item(RtcwHudItemKind::kAmmo, kBox).empty());
  CHECK(s.item(RtcwHudItemKind::kClip, kBox).at(0).text == "98");
  const auto& icon = s.item(RtcwHudItemKind::kWeaponIcon, kBox);
  CHECK(icon.size() == 1 && icon.at(0).name == worn.icon);
  CHECK(near(icon.at(0).at.w, 40) && near(icon.at(0).at.x, 120));
  s.in.on.icons = false;
  CHECK(s.item(RtcwHudItemKind::kWeaponIcon, kBox).empty());
  worn.rounds = -1;  // an axe takes none
  CHECK(s.item(RtcwHudItemKind::kClip, kBox).empty());
}
