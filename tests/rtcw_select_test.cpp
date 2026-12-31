// Tests: what weapon and held item the player wants, and the zoom of scopes and binoculars
// (games/shooters_edge/games/rtcw/client/rtcw_select.hpp, rtcw_zoom.hpp). The keys go along the
// ring and inside a group over what is held with rounds; a scope is left first; the silencer keeps
// the luger's place; an empty clip, a pickup, a reload, running and a level's first frame change
// the choice as the header says; the bar shows the group in hand; each lens keeps its range.
//
// ge:summary Tests of Return to Castle Wolfenstein's weapon and item choice and its zoom
// ge:keywords test rtcw rtcw_select rtcw_zoom weapon-select weaponbank weapalt out-of-ammo
// ge:keywords autoswitch weapon-bar scope binoculars
// ge:skill testing shooter classic
#include <cmath>
#include <initializer_list>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_zoom.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

using namespace shooters_edge::client;
using namespace ge::classic;

namespace {

// A player who holds some weapons, each loaded, and presses keys a second apart.
struct Player {
  RtcwPlayerState ps;
  RtcwSelect select;
  RtcwSelectKeys keys;
  int32_t now = 10000;

  Player(int32_t in_hand, std::initializer_list<int32_t> held) {
    ps.stats[kRtcwStatHealth] = 100;
    ps.weapon = in_hand;
    for (const int32_t w : held) give(w);
    frame();
  }
  RtcwSelectSeen seen() const { return {.ps = ps, .now_ms = now}; }
  void give(int32_t w) {
    ps.weapons[0] |= 1 << w;
    ps.ammo_clip[rtcw_sp_clip_slot(w)] = 5;
  }
  void spend(int32_t w) {
    ps.ammo[rtcw_sp_ammo_slot(w)] = 0;
    ps.ammo_clip[rtcw_sp_clip_slot(w)] = 0;
  }
  void frame() { rtcw_select_frame(select, seen()); }
  int32_t press(const char* word, int32_t number = 0) {
    now += 1000;
    rtcw_select_key(select, seen(), keys, false, word, number);
    return select.chosen;
  }
  int32_t empty() {
    ps.weapon = select.chosen;
    spend(select.chosen);
    rtcw_select_empty(select, seen());
    return select.chosen;
  }
  int32_t pick(int32_t item) {
    rtcw_select_picked(select, seen(), keys, item);
    return select.chosen;
  }
};

Player armed() {
  return {kRtcwWeaponMp40,
          {kRtcwWeaponKnife, kRtcwWeaponLuger, kRtcwWeaponSilencer, kRtcwWeaponMp40,
           kRtcwWeaponSten, kRtcwWeaponMauser, kRtcwWeaponSniperrifle}};
}

}  // namespace

TEST(rtcw_select_goes_round_the_ring) {
  Player p = armed();
  CHECK(p.select.chosen == kRtcwWeaponMp40);
  CHECK(p.press("weapnext") == kRtcwWeaponSten);
  CHECK(p.press("weapnext") == kRtcwWeaponMauser);
  CHECK(p.press("weapnext") == kRtcwWeaponKnife);
  CHECK(p.press("weapprev") == kRtcwWeaponMauser);
  p.spend(kRtcwWeaponSten);
  CHECK(p.press("weapprev") == kRtcwWeaponMp40);
  CHECK(p.press("weapprev") == kRtcwWeaponLuger);
}

TEST(rtcw_select_waits_between_keys_and_never_cuts_a_reload) {
  Player p = armed();
  p.press("weapnext");
  p.now += 149;
  CHECK(rtcw_select_key(p.select, p.seen(), p.keys, false, "weapnext", 0));
  CHECK(p.select.chosen == kRtcwWeaponSten);
  p.now += 1;
  rtcw_select_key(p.select, p.seen(), p.keys, false, "weapnext", 0);
  CHECK(p.select.chosen == kRtcwWeaponMauser);
  p.ps.weapon_state = kRtcwSpHandsReloading;
  for (const char* word : {"weapnext", "weapprev", "weapalt", "weaplastused"}) {
    CHECK(p.press(word) == kRtcwWeaponMauser);
  }
  CHECK(p.press("weaponbank", 1) == kRtcwWeaponMauser);
  CHECK(p.press("weapon", kRtcwWeaponKnife) == kRtcwWeaponMauser);
  CHECK(!rtcw_select_key(p.select, p.seen(), p.keys, false, "weapfirst", 0));
}

TEST(rtcw_select_group_keys_remember_the_last_one) {
  Player p = armed();
  CHECK(p.press("weaponbank", 3) == kRtcwWeaponMp40);  // nothing remembered: the first
  CHECK(p.press("weaponbank", 3) == kRtcwWeaponSten);
  CHECK(p.press("weaponbank", 1) == kRtcwWeaponKnife);
  CHECK(p.press("weaponbank", 3) == kRtcwWeaponSten);
  CHECK(p.press("weaponbank", 3) == kRtcwWeaponMp40);
  CHECK(p.press("weaponbank", 7) == kRtcwWeaponMp40);  // none held
  CHECK(p.press("weaponbank", 11) == kRtcwWeaponMp40);
  CHECK(p.press("weapnextinbank") == kRtcwWeaponSten);
  CHECK(p.press("weapnextinbank") == kRtcwWeaponMp40);
  CHECK(p.press("weapprevinbank") == kRtcwWeaponSten);
  CHECK(p.press("weapon", kRtcwWeaponMauser) == kRtcwWeaponMauser);
  CHECK(p.press("weapon", kRtcwWeaponMauser) == kRtcwWeaponMauser);
  CHECK(p.press("weapon", kRtcwWeaponSten) == kRtcwWeaponSten);
  CHECK(p.press("weapon", kRtcwWeaponSten) == kRtcwWeaponMp40);  // already in its group
}

TEST(rtcw_select_other_modes) {
  Player p = armed();
  p.press("weaponbank", 2);
  p.select.switches.clear();
  CHECK(p.press("weapalt") == kRtcwWeaponSilencer);
  CHECK(p.press("weaponbank", 1) == kRtcwWeaponKnife);
  CHECK(p.press("weapnext") == kRtcwWeaponSilencer);  // still screwed on
  CHECK(p.press("weapalt") == kRtcwWeaponLuger);
  CHECK(p.select.switches.size() == 4);
  CHECK(p.select.switches[0].sound == RtcwSwitchSound::kSilencerOn);
  CHECK(p.select.switches[1].sound == RtcwSwitchSound::kUsual);
  CHECK(p.select.switches[3].sound == RtcwSwitchSound::kSilencerOff);
  p.ps.entity_flags |= 0x800;  // a chair in the other hand
  CHECK(p.press("weapalt") == kRtcwWeaponLuger);
  CHECK(p.press("weapnext") == kRtcwWeaponKnife);

  Player scoped = armed();
  scoped.press("weaponbank", 4);
  CHECK(scoped.press("weapalt") == kRtcwWeaponSniperrifle);
  scoped.spend(kRtcwWeaponMauser);
  CHECK(scoped.press("weapnext") == kRtcwWeaponMauser);  // always a way out of the scope
  CHECK(scoped.press("weapalt") == kRtcwWeaponMauser);
}

TEST(rtcw_select_goes_back_to_the_one_fired) {
  Player p = armed();
  rtcw_select_fired(p.select, kRtcwWeaponMp40);
  p.press("weaponbank", 1);
  p.press("weaponbank", 4);
  CHECK(p.press("weaplastused") == kRtcwWeaponMp40);
  CHECK(p.press("weaplastused") == kRtcwWeaponMauser);
}

TEST(rtcw_select_an_empty_clip) {
  Player p = armed();
  CHECK(p.empty() == kRtcwWeaponSten);  // no twin held: the rest of the group
  p.give(kRtcwWeaponThompson);
  p.give(kRtcwWeaponMp40);
  CHECK(p.empty() == kRtcwWeaponMp40);      // from the last, the group's first
  CHECK(p.empty() == kRtcwWeaponThompson);  // its twin
  CHECK(p.empty() == kRtcwWeaponMauser);    // the group spent: on along the ring
  p.press("weapalt");
  p.give(kRtcwWeaponGarand);
  CHECK(p.empty() == kRtcwWeaponGarand);  // the scope's rifle is as empty: that one's twin

  Player last(kRtcwWeaponMp40, {kRtcwWeaponMp40});
  CHECK(last.empty() == 0);  // empty hands
}

TEST(rtcw_select_what_is_picked_up) {
  const int32_t mauser = rtcw_sp_find_weapon_item(kRtcwWeaponMauser);
  const int32_t colt = rtcw_sp_find_weapon_item(kRtcwWeaponColt);
  const int32_t knife = rtcw_sp_find_weapon_item(kRtcwWeaponKnife);
  const auto after = [&](RtcwTakeUp rule, int32_t item, std::initializer_list<int32_t> held) {
    Player p(kRtcwWeaponMp40, held);
    p.keys.take_up = rule;
    return p.pick(item);
  };
  using enum RtcwTakeUp;
  CHECK(after(kNever, mauser, {kRtcwWeaponMp40}) == kRtcwWeaponMp40);
  CHECK(after(kAlways, knife, {kRtcwWeaponMp40, kRtcwWeaponKnife}) == kRtcwWeaponKnife);
  CHECK(after(kNew, knife, {kRtcwWeaponMp40}) == kRtcwWeaponKnife);
  CHECK(after(kNew, mauser, {kRtcwWeaponMp40, kRtcwWeaponMauser}) == kRtcwWeaponMp40);
  CHECK(after(kNew, colt, {kRtcwWeaponMp40, kRtcwWeaponColt}) == kRtcwWeaponAkimbo);
  CHECK(after(kBetter, mauser, {kRtcwWeaponMp40, kRtcwWeaponMauser}) == kRtcwWeaponMauser);
  CHECK(after(kBetter, knife, {kRtcwWeaponMp40}) == kRtcwWeaponMp40);
  CHECK(after(kNewOrBetter, knife, {kRtcwWeaponMp40}) == kRtcwWeaponKnife);
  CHECK(after(kNewAndBetter, knife, {kRtcwWeaponMp40}) == kRtcwWeaponMp40);
  CHECK(after(kNewAndBetter, mauser, {kRtcwWeaponMp40}) == kRtcwWeaponMauser);
}

TEST(rtcw_select_held_items) {
  Player p = armed();
  p.pick(rtcw_sp_find_holdable_item(kRtcwHoldWine));
  CHECK(p.select.held == kRtcwHoldWine && p.select.held_at == p.now);
  p.ps.holdable[kRtcwHoldWine] = 1;
  p.ps.holdable[kRtcwHoldStamina] = 2;
  p.press("itemnext");
  CHECK(p.select.held == kRtcwHoldStamina && p.select.chosen_at == 0);
  p.press("itemnext");
  CHECK(p.select.held == kRtcwHoldWine);
  p.press("itemprev");
  CHECK(p.select.held == kRtcwHoldStamina);
  p.ps.holdable[kRtcwHoldStamina] = 0;
  rtcw_select_item_gone(p.select, p.seen());
  CHECK(p.select.held == kRtcwHoldWine);
  p.ps.holdable[kRtcwHoldWine] = 0;
  rtcw_select_item_gone(p.select, p.seen());
  CHECK(p.select.held == kRtcwHoldNone);
}

TEST(rtcw_select_a_scope_comes_down) {
  Player p = armed();
  p.press("weaponbank", 4);
  p.press("weapalt");
  p.ps.velocity[0] = 180;
  p.frame();
  CHECK(p.select.chosen == kRtcwWeaponSniperrifle);
  p.ps.velocity[1] = 30;
  p.frame();
  CHECK(p.select.chosen == kRtcwWeaponMauser);
  p.ps.velocity[0] = 0;
  p.press("weapalt");
  p.ps.weapon = kRtcwWeaponSniperrifle;
  rtcw_select_reloads(p.select, p.seen());
  CHECK(p.select.chosen == kRtcwWeaponMauser);
}

TEST(rtcw_select_the_bar_shows_the_group_in_hand) {
  Player p = armed();
  p.press("weaponbank", 4);
  p.press("weapalt");
  p.spend(kRtcwWeaponMauser);
  const auto bar = rtcw_weapon_bar(p.select, p.ps);
  CHECK(bar.size() == 2);
  CHECK(bar[0].weapon == kRtcwWeaponMauser && !bar[0].lit && bar[0].crossed);
  CHECK(bar[0].at.x == 564 && bar[0].at.y == 4 && bar[0].at.w == 72 && bar[0].at.h == 38);
  CHECK(bar[1].weapon == kRtcwWeaponSniperrifle && bar[1].lit);
  CHECK(bar[1].at.x == 542 && bar[1].at.w == 18);
  p.press("weaponbank", 3);
  const auto three = rtcw_weapon_bar(p.select, p.ps);
  CHECK(three.size() == 2 && three[1].weapon == kRtcwWeaponSten && three[1].at.y == 52);
  p.ps.stats[kRtcwStatHealth] = 0;
  CHECK(rtcw_weapon_bar(p.select, p.ps).empty());
}

TEST(rtcw_zoom_each_lens_keeps_its_range) {
  Player p = armed();
  RtcwZoom zoom;
  const RtcwZoomSettings set;
  const auto view = [&] { return rtcw_zoom_view(zoom, set, p.ps, 90, 0.75f, p.now); };
  CHECK(view().fov_x == 90 && view().turn == 1 && view().sway_yaw == 0);
  CHECK(std::fabs(view().fov_y - 73.7398f) < 0.001f);
  CHECK(!rtcw_select_key(p.select, p.seen(), p.keys, true, "weapnext", 0));  // the wheel zooms

  p.ps.weapon = kRtcwWeaponSniperrifle;
  rtcw_zoom_weapon(zoom, set, kRtcwWeaponMauser, kRtcwWeaponSniperrifle, p.now);
  CHECK(view().fov_x == 15 && zoom.flash_ms == 900);
  CHECK(std::fabs(view().turn - 0.1f) < 1e-6f);
  CHECK(view().sway_yaw != 0);
  for (int i = 0; i < 9; ++i) rtcw_zoom_key(zoom, set, p.ps.weapon, true);
  CHECK(view().fov_x == 4);
  for (int i = 0; i < 19; ++i) rtcw_zoom_key(zoom, set, p.ps.weapon, false);
  CHECK(view().fov_x == 20);

  p.ps.weapon = kRtcwWeaponMauser;
  rtcw_zoom_weapon(zoom, set, kRtcwWeaponSniperrifle, kRtcwWeaponMauser, p.now + 1000);
  p.now += 1000;
  CHECK(view().fov_x == 90);
}

TEST(rtcw_zoom_binoculars_open_and_close) {
  Player p = armed();
  RtcwZoom zoom;
  const RtcwZoomSettings set;
  const auto width = [&](int32_t later) {
    p.now += later;
    return rtcw_zoom_view(zoom, set, p.ps, 90, 0.75f, p.now).fov_x;
  };
  p.ps.entity_flags = 0x400000;
  CHECK(width(0) == 90);
  CHECK(width(75) == 56.25f);
  CHECK(width(75) == 22.5f);
  p.ps.entity_flags = 0;
  CHECK(width(1000) == 22.5f);
  CHECK(width(75) == 56.25f);
  CHECK(width(75) == 90);
  p.ps.entity_flags = 0x400000;
  width(0);
  p.ps.stats[kRtcwStatHealth] = 0;
  CHECK(width(200) == 90);
  p.ps.entity_flags = 0x40;  // behind a mounted gun
  CHECK(width(0) == 55);
}

namespace {

// A match's player with those weapons, each loaded, the first of them in hand.
struct Fighter {
  RtcwPlayerState ps;
  RtcwSelect select;
  int32_t now = 10000;

  explicit Fighter(std::initializer_list<int32_t> held) {
    select.release = RtcwRelease::kMulti;
    ps.stats[kRtcwStatHealth] = 100;
    ps.weapon = *held.begin();
    for (const int32_t w : held) {
      ps.weapons[w / 32] |= int32_t(1U << (uint32_t(w) % 32));
      ps.ammo_clip[rtcw_mp_weapon(w).clip_of] = 5;
    }
    rtcw_select_frame(select, {.ps = ps, .now_ms = now});
  }
  int32_t press(const char* word, int32_t number) {
    now += 1000;
    rtcw_select_key(select, {.ps = ps, .now_ms = now}, {}, false, word, number);
    return select.chosen;
  }
  // The one in hand has fired its last.
  int32_t empty() {
    ps.weapon = select.chosen;
    ps.ammo[rtcw_mp_weapon(select.chosen).ammo_of] = 0;
    ps.ammo_clip[rtcw_mp_weapon(select.chosen).clip_of] = 0;
    rtcw_select_empty(select, {.ps = ps, .now_ms = now});
    return select.chosen;
  }
};

}  // namespace

TEST(rtcw_select_a_matchs_number_keys) {
  Fighter medic{kRtcwMpWeaponMp40,         kRtcwMpWeaponKnife,  kRtcwMpWeaponLuger,
                kRtcwMpWeaponMedicSyringe, kRtcwMpWeaponMedkit, kRtcwMpWeaponGrenadeLauncher};
  const int32_t expected[] = {kRtcwMpWeaponKnife,        kRtcwMpWeaponLuger,
                              kRtcwMpWeaponMp40,         kRtcwMpWeaponGrenadeLauncher,
                              kRtcwMpWeaponMedicSyringe, kRtcwMpWeaponMedkit};
  int32_t key = 0;
  for (const int32_t weapon : expected) {
    ++key;
    CHECK(medic.press("weaponbank", key) == weapon);
    CHECK(medic.press("weaponbank", 3) == kRtcwMpWeaponMp40);
    CHECK(medic.press("weapon", key) == weapon);
  }
}

TEST(rtcw_select_a_match_goes_on_with_what_serves_in_a_fight) {
  Fighter soldier{kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponKnife, kRtcwMpWeaponColt};
  CHECK(soldier.empty() == kRtcwMpWeaponColt);
  CHECK(soldier.empty() == kRtcwMpWeaponKnife);
  Fighter engineer{kRtcwMpWeaponDynamite, kRtcwMpWeaponPliers, kRtcwMpWeaponThompson};
  CHECK(engineer.empty() == kRtcwMpWeaponPliers);
}

TEST(rtcw_select_a_new_life_takes_up_what_it_begins_with) {
  Fighter p{kRtcwMpWeaponMp40, kRtcwMpWeaponLuger};
  CHECK(p.press("weaponbank", 2) == kRtcwMpWeaponLuger);
  p.ps.weapon = kRtcwMpWeaponMp40;
  rtcw_select_reborn(p.select, {.ps = p.ps, .now_ms = p.now});
  CHECK(p.select.chosen == kRtcwMpWeaponMp40);
}
