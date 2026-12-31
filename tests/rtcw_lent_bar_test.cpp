// This game's status bar under another game's rules: the weapon, its rounds, the wounds, what was
// picked up and the played game's own things beside it.
//
// ge:summary Tests: a classic status with this game's weapons in its slots, told to this game's HUD
// ge:keywords rtcw classic-remix cr_items rtcw_lent_bar lent-bar status-bar keys test
// ge:skill ui classic
#include "shooters_edge/games/rtcw/client/rtcw_lent_bar.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace gc = ge::classic;

namespace {

std::string_view in_hand(std::string_view arm) {
  return gc::lent_named(shooters_edge::server::rtcw_lent().arms, arm)->held;
}

// The knife, the pistol and the submachine gun in the first three slots.
struct Lent {
  std::array<std::string_view, 3> held{in_hand("knife"), in_hand("luger"), in_hand("mp40")};
  hud::Status st;
  cl::RtcwLentBar bar;
  Lent() {
    st.owned = 0b11;
    st.weapon = hud::Weapon::double_shotgun;
    st.ammo[0] = 40;
  }
  void at(double t, std::string_view centre = {}) { bar.step(st, held, centre, t); }
};

ge::ui::Image picture() {
  ge::ui::Image p;
  p.width = p.height = 1;
  p.rgba.assign(4, 255);
  return p;
}

}  // namespace

TEST(every_lent_weapon_and_box_is_known_by_its_model) {
  const gc::LentThings& lent = shooters_edge::server::rtcw_lent();
  for (const gc::LentArm& a : lent.arms) {
    CHECK_MSG(cl::rtcw_lent_weapon(a.held) > 0, std::string(a.name));
    if (!a.lies.empty()) CHECK(cl::rtcw_lent_name(a.lies) == a.title);
  }
  for (const gc::LentAmmo& a : lent.ammo) CHECK(!cl::rtcw_lent_name(a.model).empty());
  CHECK(cl::rtcw_lent_weapon("progs/v_shot.mdl") == 0 && cl::rtcw_lent_weapon("") == 0);
}

TEST(the_weapon_in_hand_shows_its_one_count) {
  Lent l;
  l.at(1);
  CHECK(l.bar.player.weapon == gc::kRtcwWeaponMp40 && l.bar.worn.rounds == 40);
  CHECK(l.bar.player.stats[gc::kRtcwStatHealth] == 100);
  CHECK(l.bar.memory.bar_since == 0);  // nothing was changed yet
  l.st.weapon = hud::Weapon::melee;
  l.at(2);
  CHECK(l.bar.player.weapon == gc::kRtcwWeaponKnife && l.bar.worn.rounds == -1);
  CHECK(l.bar.memory.bar_since == l.bar.time && !l.bar.memory.bar.empty());
  l.at(0.5);  // the next level
  CHECK(l.bar.memory.bar_since == 0);
}

TEST(weapons_told_by_number_need_no_slots) {
  hud::Status st;
  st.lent.set = true;
  st.lent.carried = 1U << 2 | 1U << 5;
  st.lent.in_hand = 5;
  st.lent.held[2] = in_hand("knife");
  st.lent.held[5] = in_hand("mp40");
  st.lent.held[6] = in_hand("luger");  // known, not carried
  st.lent.ammo[2] = -1;
  st.lent.ammo[5] = 32;
  cl::RtcwLentBar bar;
  bar.step(st, {}, {}, 1);
  CHECK(bar.player.weapon == gc::kRtcwWeaponMp40 && bar.worn.rounds == 32);
  const auto has = [&](int32_t w) { return (bar.player.weapons[w / 32] >> w % 32 & 1) != 0; };
  CHECK(has(gc::kRtcwWeaponKnife) && has(gc::kRtcwWeaponMp40) && !has(gc::kRtcwWeaponLuger));
  st.lent.in_hand = 2;
  bar.step(st, {}, {}, 2);
  CHECK(bar.player.weapon == gc::kRtcwWeaponKnife && bar.worn.rounds == -1);
}

TEST(what_is_picked_up_is_named_and_the_centre_is_told) {
  Lent l;
  l.at(1);
  l.st.picked_at_s = 2;
  l.st.picked_model = gc::lent_named(shooters_edge::server::rtcw_lent().arms, "mp40")->lies;
  l.at(2, "A secret");
  CHECK(l.bar.memory.taken == "MP40" && l.bar.memory.taken_since == l.bar.time);
  CHECK(l.bar.memory.centre == "A secret");
}

TEST(the_played_games_keys_and_powers_stand_beside_the_bar) {
  hud::Status st;
  st.key_gold = true;
  st.power_s[size_t(hud::Power::damage)] = 12.4;
  st.frags = 7;
  hud::HudArt pictures;
  pictures.key[1] = picture();
  pictures.power[size_t(hud::Power::damage)] = picture();
  ge::gen3::PictureBook book;
  hud::RtcwHudOps ops;
  cl::rtcw_lent_extras(st, pictures, false, book, ops);
  CHECK(ops.size() == 3 && book.pictures.size() == 2);  // two pictures and the seconds
  CHECK(std::ranges::count(ops, "13", &hud::RtcwHudOp::text) == 1);
  cl::rtcw_lent_extras(st, pictures, true, book, ops);
  CHECK(std::ranges::count(ops, "7", &hud::RtcwHudOp::text) == 1);
}

TEST(a_weapon_lies_on_its_side_unless_its_model_is_made_for_the_floor) {
  const cl::RtcwLentLying luger = cl::rtcw_lent_lying("models/weapons2/luger/luger.mdc");
  CHECK(luger.size == 1.5F && luger.roll == 90);
  const cl::RtcwLentLying made = cl::rtcw_lent_lying("models/weapons2/mp40/pu_mp40.mdc");
  CHECK(made.size == 1.5F && made.roll == 0);
  CHECK(cl::rtcw_lent_lying("progs/g_shot.mdl").size == 1);
}
