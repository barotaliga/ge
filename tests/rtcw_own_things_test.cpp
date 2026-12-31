// Shooter's Edge's own things in Return to Castle Wolfenstein (`cr_items se`): which of ours stands
// for each of the game's models and pictures, which is held, and what the window's hand is told.
//
// ge:summary Tests our own things in this game: the table, the held set, pictures, hand, reload
// ge:keywords test rtcw own-things rtcw_own_thing rtcw_own_held rtcw_own_pictured cr_items_look
// ge:keywords rtcw_reload_share smoke-grenade item-upright
// ge:skill classic shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"

#include <memory>
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_gun.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_pictures.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {
extern const ClientModule rtcw_client_module;
}

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using gc::RtcwRelease;

namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return out;
}

cl::DemoState told_by(const gc::RtcwPlayerState& ps, RtcwRelease release, bool ours,
                      bool shown = true) {
  cl::DemoState s;
  s.module = &cl::rtcw_client_module;
  s.player = ps.client;
  if (ours) s.serverinfo.emplace_back("cr_items_look", "se");
  auto view = std::make_shared<cl::RtcwDemoView>();
  view->release = release;
  view->player = ps;
  view->time_ms = ps.command_time;
  view->scene.hand.shown = shown;
  cl::rtcw_reload_told(release, ps, view->scene.hand);
  s.module_view = view;
  return s;
}

}  // namespace

TEST(every_row_names_a_thing_of_ours_and_none_is_there_twice) {
  std::string why, unbuilt, twice, empty;
  std::set<std::string> files, wanted;
  for (const cl::RtcwOwnThing& t : cl::rtcw_own_things()) {
    if (!files.insert(lower(t.file)).second) twice += std::string(t.file) + " ";
    if (t.lies.empty() && t.flies.empty()) empty += std::string(t.file) + " ";
    wanted.emplace(t.lies), wanted.emplace(t.flies);
    CHECK(cl::rtcw_own_thing(t.file) == &t);
  }
  CHECK_MSG(twice.empty(), twice);
  CHECK_MSG(empty.empty(), empty);
  wanted.erase("");  // a place it is never seen in
  const gc::OwnWeapons* guns = gc::own_weapons(&why, true);
  const gc::OwnItems* rest = gc::own_items(gc::kOwnThings, &why, true);
  for (const std::string& name : wanted)
    if (!(guns && guns->things.contains(name)) && !(rest && rest->find(name)))
      unbuilt += name + " ";
  CHECK_MSG(unbuilt.empty(), unbuilt + why);
  CHECK(cl::rtcw_own_thing("MODELS/weapons2/MP40/mp40.md3")->lies == "machine_gun");
}

TEST(what_a_level_lays_down_to_fight_with_is_ours_and_what_its_story_needs_is_not) {
  for (const gc::RtcwSpItem& row : gc::rtcw_sp_items()) {
    const std::string_view model = row.models[0];
    if (model.empty()) continue;
    if (row.class_name == "weapon_gauntlet") continue;  // no map of the game's lays one down
    const bool ours = cl::rtcw_own_thing(model) != nullptr;
    const std::string name = std::string(row.class_name) + " " + std::string(model);
    if (row.kind == gc::kRtcwItemWeapon || row.kind == gc::kRtcwItemAmmo) CHECK_MSG(ours, name);
    if (row.kind == gc::kRtcwItemTreasure || row.kind == gc::kRtcwItemKey ||
        row.kind == gc::kRtcwItemClipboard || row.kind == gc::kRtcwItemHoldable)
      CHECK_MSG(!ours, name);
  }
  for (const char* kept :
       {"models/powerups/health/health_w.md3", "models/multiplayer/pliers/pliers.md3",
        "models/multiplayer/syringe/syringe.md3", "models/multiplayer/medpack/medpack.md3",
        "models/multiplayer/smokegrenade/smokegrenade.md3"})
    CHECK_MSG(cl::rtcw_own_thing(kept) == nullptr, std::string(kept));
}

TEST(each_weapon_held_has_one_place_and_the_tools_have_none) {
  using gc::RtcwRelease;
  std::set<int32_t> filled;
  for (int32_t w = 1; w < 32; ++w)
    for (const RtcwRelease release : {RtcwRelease::kSingle, RtcwRelease::kMulti})
      if (const int32_t at = cl::rtcw_own_held(release, w); at >= 0) filled.insert(at);
  CHECK(filled.size() == size_t{16});
  for (const int32_t at : filled) CHECK(!cl::rtcw_own_held_name(at).empty());
  CHECK(cl::rtcw_own_held_name(16).empty());
  CHECK(cl::rtcw_own_held(RtcwRelease::kSingle, 0) == -1);
  const auto held = [](RtcwRelease release, int32_t weapon) {
    return cl::rtcw_own_held_name(cl::rtcw_own_held(release, weapon));
  };
  CHECK(held(RtcwRelease::kSingle, gc::kRtcwWeaponSilencer) == "pistol");
  CHECK(held(RtcwRelease::kSingle, gc::kRtcwWeaponSnooperscope) == "night_rifle");
  CHECK(held(RtcwRelease::kMulti, gc::kRtcwMpWeaponDynamite) == "planted_charge");
  CHECK(cl::rtcw_own_held(RtcwRelease::kMulti, gc::kRtcwMpWeaponSmokeGrenade) == -1);
}

TEST(the_set_is_the_shared_hands_in_its_order) {
  int32_t place = 0;
  for (const std::string_view name : gc::kOwnInRtcw)
    CHECK_MSG(cl::rtcw_own_held_name(place++) == name, std::string(name));
}

TEST(a_picture_of_the_bar_is_ours_chosen_or_not_and_a_keys_stays) {
  CHECK(cl::rtcw_own_pictured("icons/iconw_luger_1.tga") == "pistol");
  CHECK(cl::rtcw_own_pictured("icons/iconw_MP40_1_select.tga") == "machine_gun");
  CHECK(cl::rtcw_own_pictured("icons/iconw_mp40_1") == "machine_gun");
  CHECK(cl::rtcw_own_pictured("icons/iconw_pliers_1.tga").empty());
  CHECK(cl::rtcw_own_pictured("gfx/2d/hudchars.tga").empty());
}

TEST(the_windows_hand_is_told_only_when_the_server_says_ours) {
  gc::RtcwPlayerState ps{};
  ps.weapon = gc::kRtcwWeaponThompson;
  for (const bool ours : {false, true}) {
    cl::DemoState s = told_by(ps, RtcwRelease::kSingle, ours);
    cl::rtcw_tell_own_hand(s);
    cl::rtcw_tell_own_shot(s, 2500);
    CHECK(s.stats[cl::kStatWeapon] == (ours ? 1 : 0));
    CHECK((s.fired[0] == 2.5) == ours);
  }
  cl::DemoState s = told_by(ps, RtcwRelease::kSingle, true);
  CHECK(cl::rtcw_own_held_name(cl::rtcw_demo_weapon(s)) == "submachine_gun");
  s = told_by(ps, RtcwRelease::kSingle, true, false);
  cl::rtcw_tell_own_hand(s);  // a scope is up
  CHECK(s.stats[cl::kStatWeapon] == 0);
}

TEST(a_reload_runs_from_nothing_to_whole_in_the_time_the_rules_give_it) {
  for (const RtcwRelease release : {RtcwRelease::kSingle, RtcwRelease::kMulti}) {
    const bool single = release == RtcwRelease::kSingle;
    gc::RtcwPlayerState ps{};
    ps.weapon = single ? int32_t{gc::kRtcwWeaponMp40} : int32_t{gc::kRtcwMpWeaponMp40};
    ps.command_time = 10000;
    const int32_t takes =
        single ? gc::rtcw_sp_weapon(ps.weapon).reload_ms : gc::rtcw_mp_weapon(ps.weapon).reload_ms;
    CHECK(takes > 0);
    ps.weapon_time = takes;
    const auto share = [&](int32_t later_ms) {
      const cl::DemoState s = told_by(ps, release, true);
      cl::RtcwDemoView v = *cl::rtcw_demo_view(s);
      v.time_ms += later_ms;
      return cl::rtcw_reload_share(v);
    };
    CHECK(share(0) < 0);  // the weapon is busy, but not being loaded
    ps.weapon_state =
        single ? int32_t{gc::kRtcwSpHandsReloading} : int32_t{gc::kRtcwMpHandsReloading};
    CHECK(share(0) == 0);
    CHECK(share(takes) == 1);
    CHECK(share(takes + 100) == 1);
    const double half = share(takes / 2);
    CHECK(half > 0.49 && half < 0.51);
    ps.weapon_time = takes / 2;  // a later snapshot says the same
    CHECK(share(0) > 0.49 && share(0) < 0.51);
  }
}
