// What lies about in Return to Castle Wolfenstein's campaign: what an item gives its taker, and
// items on a bare floor put down, walked over, looked at, dropped by the dead and come back.
//
// ge:summary Tests: Return to Castle Wolfenstein's single player items and pickups
// ge:keywords rtcw item pickup weapon ammo health drop clipboard treasure autoactivate test
// ge:skill shooter
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

int32_t row(std::string_view name) { return gc::rtcw_sp_find_item(name); }

// One in play with full health and nothing in hand.
gc::RtcwPlayerState taker() {
  gc::RtcwPlayerState ps;
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = 100;
  return ps;
}

bool holds(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32) & 1U) != 0;
}

// `name` offered to `ps`, and taken when it is wanted.
bool offered(gc::RtcwPlayerState& ps, std::string_view name, int32_t count = 0,
             int32_t helpings = 0, int32_t skill = 0) {
  ge::core::Rng dice = ge::core::make_rng(3);
  const gc::RtcwOffer offer{.item = &gc::rtcw_sp_items()[size_t(row(name))],
                            .helpings = helpings,
                            .count = count,
                            .skill = skill};
  if (!gc::rtcw_sp_wants(offer, ps)) return false;
  gc::rtcw_sp_take(offer, ps, dice);
  return true;
}

// A floor at 0 with the player at its middle, and the map's things.
class Floor {
 public:
  explicit Floor(const std::string& things, bool asks = true) {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor[2][3] = {{-600, -600, -32}, {600, 600, 0}};
    world.models[0].push_back(br::box_brush(floor[0], floor[1]));
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    const std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"} )" +
        things;
    CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*tracer_), now_, 5), r->fault);
    const std::string info = std::string("\\name\\BJ\\cg_autoactivate\\") + (asks ? "1" : "0");
    CHECK(sv::rtcw_rules_connect(*r, 0, info, true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;  // the level is under way
    pass(300);
  }

  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  // The player set down at `x` and moved for a moment, with `buttons` held.
  void stand(float x, int32_t buttons = 0) {
    player().origin[0] = x;
    player().velocity[0] = 0;
    gc::RtcwCommand cmd;
    cmd.buttons = uint8_t(buttons);
    cmd.server_time = player().command_time + 50;
    sv::rtcw_rules_move(*r, 0, cmd);
  }
  gc::RtcwPlayerState& player() { return r->game.clients[0]; }
  sv::RtcwEnt& ent(const sv::RtcwItemOut& i) { return r->game.ents[size_t(i.entity)]; }
  // The last events the player was given.
  bool heard(int32_t event, int32_t parm) {
    for (int n = 0; n < gc::kRtcwMaxEvents; ++n)
      if (player().events[n] == event && player().event_parms[n] == parm) return true;
    return false;
  }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

std::string thing(std::string_view name, std::string_view more = "", int x = 200, int z = 40) {
  return "{ \"classname\" \"" + std::string(name) + "\" \"origin\" \"" + std::to_string(x) + " 0 " +
         std::to_string(z) + "\" " + std::string(more) + "} ";
}

}  // namespace

TEST(a_weapon_comes_loaded_once_and_with_its_partner) {
  gc::RtcwPlayerState ps = taker();
  CHECK(offered(ps, "weapon_colt", 20));
  const int32_t clip = gc::rtcw_sp_weapon(gc::kRtcwWeaponColt).clip_most;
  CHECK(ps.ammo_clip[gc::kRtcwWeaponColt] == clip);
  const int32_t kind = gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponColt);
  CHECK(ps.ammo[kind] == 20 - clip);
  CHECK(!holds(ps, gc::kRtcwWeaponAkimbo) && offered(ps, "weapon_colt", 1));
  CHECK(holds(ps, gc::kRtcwWeaponAkimbo));
  CHECK(offered(ps, "weapon_mauserRifle", -1) && !ps.ammo_clip[gc::kRtcwWeaponMauser]);
  // Left to chance: at least four, never more than a clip.
  CHECK(offered(ps, "weapon_mauserRifle"));
  const int32_t some = ps.ammo[gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMauser)];
  CHECK(some >= 4 && some <= gc::rtcw_sp_weapon(gc::kRtcwWeaponMauser).clip_most);
  ps.ammo[kind] = gc::rtcw_sp_weapon(kind).ammo_most;
  CHECK(!offered(ps, "weapon_colt", 1));
}

TEST(grenades_are_all_in_the_hand) {
  gc::RtcwPlayerState ps = taker();
  const int32_t most = gc::rtcw_sp_weapon(gc::kRtcwWeaponGrenadeLauncher).clip_most;
  CHECK(offered(ps, "weapon_grenadelauncher", 2));
  CHECK(ps.ammo_clip[gc::kRtcwWeaponGrenadeLauncher] == 2);
  CHECK(ps.ammo[gc::kRtcwWeaponGrenadeLauncher] == 0);
  CHECK(offered(ps, "weapon_grenadelauncher", 100));
  CHECK(ps.ammo_clip[gc::kRtcwWeaponGrenadeLauncher] == most);
  CHECK(ps.ammo[gc::kRtcwWeaponGrenadeLauncher] == 0);
  CHECK(!offered(ps, "weapon_grenadelauncher", 1));
}

TEST(what_heals_goes_by_the_skill_and_stops_at_the_most) {
  struct Meal {
    std::string_view name;
    int32_t before, count, helpings, skill, after;
  };
  for (const Meal& m :
       {Meal{"item_health", 50, 0, 0, 0, 75}, Meal{"item_health", 50, 0, 0, 2, 65},
        Meal{"item_health", 50, 7, 0, 2, 57}, Meal{"item_health", 90, 0, 0, 0, 100},
        Meal{"item_health_turkey", 20, 0, 2, 0, 65}, Meal{"item_health_turkey", 20, 0, 1, 0, 35},
        Meal{"item_health_small", 99, 0, 0, 0, 109}}) {
    gc::RtcwPlayerState ps = taker();
    ps.stats[gc::kRtcwStatHealth] = m.before;
    CHECK(offered(ps, m.name, m.count, m.helpings, m.skill));
    CHECK_MSG(ps.stats[gc::kRtcwStatHealth] == m.after, std::string(m.name));
  }
  gc::RtcwPlayerState ps = taker();
  CHECK(!offered(ps, "item_health"));
  ps.stats[gc::kRtcwStatHealth] = 1;
  CHECK(!offered(ps, "item_health_turkey", 0, gc::kRtcwItemSpent));
  CHECK(offered(ps, "item_armor_body") && ps.stats[gc::kRtcwStatArmor] == 75);
  CHECK(offered(ps, "item_armor_body") && ps.stats[gc::kRtcwStatArmor] == 100);
  CHECK(!offered(ps, "item_armor_head"));
}

TEST(drinks_books_and_keys_are_kept) {
  gc::RtcwPlayerState ps = taker();
  ps.stats[gc::kRtcwStatHealth] = 50;
  for (const int32_t banked : {25000, 50000, 60000}) {
    CHECK(offered(ps, "item_stamina_brandy"));
    CHECK(ps.powerups[gc::kRtcwPowerNofatigue] == banked);
  }
  CHECK(ps.stats[gc::kRtcwStatHealth] == 80 && !offered(ps, "item_stamina_stein"));
  CHECK(offered(ps, "holdable_wine") && ps.holdable[gc::kRtcwHoldWine] == 3);
  CHECK(offered(ps, "holdable_book2") && ps.holdable[gc::kRtcwHoldBook2] == 1);
  CHECK(ps.stats[gc::kRtcwStatHoldable] == (1 << gc::kRtcwHoldWine | 1 << gc::kRtcwHoldBook2));
  CHECK(offered(ps, "key_binocs") && ps.stats[gc::kRtcwStatKeys] == 1 << gc::kRtcwKeyBinocs);
}

TEST(a_held_bottle_heals_and_a_held_book_opens) {
  Floor f("");
  gc::RtcwPlayerState& ps = f.player();
  ps.stats[gc::kRtcwStatHealth] = 60;
  ps.holdable[gc::kRtcwHoldWine] = 3;
  ps.holdable[gc::kRtcwHoldBook2] = 1;
  const auto use = [&](int32_t held) {
    f.stand(0);
    gc::RtcwCommand cmd;
    cmd.buttons = gc::kRtcwButtonUseHoldable;
    cmd.holdable = uint8_t(held);
    cmd.server_time = ps.command_time + 50;
    sv::rtcw_rules_move(*f.r, 0, cmd);
  };
  use(gc::kRtcwHoldWine);
  CHECK(ps.stats[gc::kRtcwStatHealth] == 85 && ps.holdable[gc::kRtcwHoldWine] == 2);
  use(gc::kRtcwHoldWine);
  CHECK(ps.stats[gc::kRtcwStatHealth] == 100);
  use(gc::kRtcwHoldBook2);
  CHECK(f.heard(sv::kRtcwSpEventBook, 2) && ps.holdable[gc::kRtcwHoldBook2] == 1);
}

TEST(the_maps_items_fall_to_the_floor_and_are_walked_over) {
  Floor t(thing("weapon_mauserRifle", "\"count\" \"15\"") +
          thing("item_health", R"("spawnflags" "1")", 400));
  CHECK(t.r->items.all.size() == 2 && t.r->items.stuck == 0);
  const sv::RtcwItemOut rifle = t.r->items.all.at(0), hung = t.r->items.all.at(1);
  CHECK(std::fabs(t.ent(rifle).r.origin.z) < 1 && t.ent(hung).r.origin.z == 40);
  CHECK(t.ent(rifle).s.ground_entity == gc::kRtcwEntityWorld && t.ent(rifle).r.linked);
  const std::string& known = t.r->texts[size_t(sv::kRtcwSpTextItems)];
  CHECK(known[size_t(rifle.item)] == '1' && known[size_t(row("weapon_colt"))] == '0');
  t.stand(140);
  CHECK(t.r->items.taken == 0);
  t.stand(160);
  CHECK(t.r->items.taken == 1 && holds(t.player(), gc::kRtcwWeaponMauser));
  CHECK(!t.ent(rifle).r.linked && t.heard(sv::kRtcwSpEventPickup, rifle.item));
  t.pass(60000);
  CHECK(!t.ent(rifle).r.linked);
}

TEST(a_weapon_on_a_stand_is_told_with_the_stand_s_hold) {
  Floor t(thing("weapon_mp40", R"("stand" "2")") + thing("weapon_mp40", "", 400));
  CHECK(t.ent(t.r->items.all.at(0)).s.frame == 2 && t.ent(t.r->items.all.at(1)).s.frame == 0);
}

TEST(a_client_that_does_not_ask_takes_only_with_the_use_key) {
  Floor t(thing("item_armor_head", R"("spawnflags" "1")", 40, 60), false);
  t.stand(0);
  CHECK(t.r->items.taken == 0);
  t.stand(0, gc::kRtcwButtonActivate);
  CHECK(t.r->items.taken == 1 && t.player().stats[gc::kRtcwStatArmor] == 25);
}

TEST(a_clipboard_is_read_and_stays_when_the_map_says_so) {
  Floor t(thing("item_clipboard", R"("spawnflags" "5" "message" "a" "notebookpage" "3")", 40, 60) +
          thing("item_clipboard", R"("spawnflags" "1" "message" "b")", -60));
  const sv::RtcwItemOut stays = t.r->items.all.at(0), goes = t.r->items.all.at(1);
  t.stand(0);
  CHECK(!t.heard(sv::kRtcwSpEventPopup, 1));
  t.stand(0, gc::kRtcwButtonActivate);
  CHECK(t.r->texts[size_t(sv::kRtcwSpTextClipboards + 1)] == "a");
  CHECK(t.heard(sv::kRtcwSpEventPopup, 1) && t.heard(sv::kRtcwSpEventGivePage, 3));
  CHECK(t.ent(stays).r.linked && t.ent(goes).r.linked);
  CHECK(sv::rtcw_item_activate(*t.r, goes.entity, 0) && !t.ent(goes).r.linked);
}

TEST(a_meal_leaves_its_plate_and_treasure_is_counted) {
  Floor t(thing("item_health_turkey") + thing("item_treasure", "", 400));
  t.player().stats[gc::kRtcwStatHealth] = 1;
  sv::RtcwEnt& meal = t.ent(t.r->items.all.at(0));
  for (const int32_t left : {1, gc::kRtcwItemSpent, gc::kRtcwItemSpent}) {
    t.stand(200);
    CHECK_MSG(meal.s.density == left && meal.r.linked, "density " + std::to_string(meal.s.density));
  }
  CHECK(t.player().stats[gc::kRtcwStatHealth] == 1 + 35 + 15);
  const std::string before = t.r->texts[size_t(sv::kRtcwSpTextStats)];
  t.stand(400);
  CHECK(t.r->campaign.mission.treasure_found == 1);
  CHECK(t.r->texts[size_t(sv::kRtcwSpTextStats)] != before);
}

TEST(an_item_waits_for_its_name_uses_what_it_names_and_comes_back) {
  Floor t(thing("item_armor_head", R"("targetname" "late")") +
          thing("item_armor_head", R"("target" "late" "wait" "2")", -200));
  sv::RtcwEnt& late = t.ent(t.r->items.all.at(0));
  sv::RtcwEnt& back = t.ent(t.r->items.all.at(1));
  CHECK(!late.r.linked && back.r.linked);
  t.stand(-200);
  CHECK(late.r.linked && !back.r.linked && late.s.events[0] == sv::kRtcwSpEventItemBack);
  t.stand(0);
  t.pass(1900);
  CHECK(!back.r.linked);
  t.pass(150);
  CHECK(back.r.linked);
}

TEST(a_dropped_weapon_flies_lands_and_is_gone_once_taken) {
  Floor t("");
  t.r->campaign.drops.push_back({0, gc::kRtcwWeaponMauser});
  t.pass(50);
  CHECK(t.r->campaign.drops.empty() && t.r->items.all.size() == 1);
  const sv::RtcwItemOut gun = t.r->items.all.at(0);
  CHECK(t.ent(gun).s.pos.kind == gc::kRtcwTrGravity && t.ent(gun).s.other_entity2 == 1);
  t.pass(5000);
  const sv::RtcwEnt& e = t.ent(gun);
  CHECK(e.s.pos.kind != gc::kRtcwTrGravity && e.s.ground_entity == gc::kRtcwEntityWorld);
  const sh::Vec3f at = e.r.origin;
  CHECK_MSG(at.x > 60 && at.z >= 0 && at.z <= 1 && at.x == std::trunc(at.x), std::to_string(at.x));
  t.stand(at.x);
  CHECK(holds(t.player(), gc::kRtcwWeaponMauser));
  t.pass(50);
  CHECK(t.r->items.all.empty() && !e.r.linked);
}

TEST(the_campaigns_player_is_told_as_the_allies) {
  Floor f("");
  CHECK(f.player().team == 1);  // the guards are 0: lightning passes its own side by
  CHECK(f.r->game.ents[0].s.team == 1);
}
