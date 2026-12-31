// Another game's lent weapons and items in Quake II's places (`cr_items rtcw` there, the server's
// `sv_wear rtcw`), on the sample's numbers: each weapon stands in its place, fires at the lender's
// pace for its rounds and does its damage; a knife's cut lands after the swing; an arc and a fire
// hold who they reach; boxes, armour and health give the lender's amounts; the items are told by
// the lender's names; and what is not lent stays the game's.
//
// ge:summary Tests another game's lent weapons and items in Quake II's places
// ge:keywords test remix cr_items rtcw sv_wear q2 lent-arms sq_lent fire-run knife arc flamethrower
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/lent_deaths.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sv = shooters_edge::server;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gc = ge::classic;

namespace {

const gc::LentThings& kSample = shooters_edge::labs::kLentSample;

// A wide floor, one start facing +x.
std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -1024, -16}, hi[3] = {1024, 1024, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error),
            error);
  return map;
}

// Ana the shooter and Ben, each put back at his place before every frame.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  int players = 1;
  sh::Vec3f at[2] = {{-600, 0, 24}, {600, 0, 24}};
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

void put(sv::Q2Player& p, sh::Vec3f at) {
  p.move.origin[0] = static_cast<int16_t>(at.x * 8);
  p.move.origin[1] = static_cast<int16_t>(at.y * 8);
  p.move.origin[2] = static_cast<int16_t>(at.z * 8);
  for (auto& v : p.move.velocity) v = 0;
  for (int16_t& v : p.move.delta_angles) v = 0;
  p.forced = false;
}

void tick(Stage& d, uint8_t buttons, float pitch = 0, int impulse = 0) {
  for (int c = 0; c < d.players; c++) put(d.p(c), d.at[c]);
  sh::Packet packets[2];
  ++d.sequence;
  for (int c = 0; c < d.players; c++) {
    packets[c].client = c;
    packets[c].sequence = d.sequence;
    sh::MoveCmd cmd;
    cmd.msec = 13;
    if (c == 0) {
      cmd.buttons = buttons;
      cmd.angles = {pitch, 0, 0};
      cmd.impulse = static_cast<uint8_t>(impulse);
    }
    packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
  }
  d.r.frame(packets, d.players);
}

std::unique_ptr<Stage> stage(const char* wear = "rtcw", const gc::LentThings* things = &kSample) {
  sv::lend_things("rtcw", things);
  auto d = std::make_unique<Stage>();
  d->r = sv::q2_runner(sv::make_q2_server({}));
  d->r.console("deathmatch 1");
  d->r.console(std::string("set sv_wear \"") + wear + "\"");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = hall();
  std::string error;
  CHECK_MSG(d->r.start(spec, error), error);
  d->r.connect(0, "Ana", false, false);
  tick(*d, 0);
  d->r.connect(1, "Ben", false, false);
  d->players = 2;
  for (int i = 0; i < 160; i++) tick(*d, 0);
  return d;
}

const gc::LentArm& row(const char* name) { return *gc::lent_named(kSample.arms, name); }

int ammo(const sv::SqBody& b, sv::SqAmmo a) { return b.ammo[static_cast<int>(a)]; }

void arm(Stage& d, const char* item, int key, sv::SqWeapon weapon) {
  CHECK_MSG(sv::sq_pick_up(sv::sq_item(item), d.p(0).body, true, 0, 0), item);
  for (int i = 0; i < 90; i++) tick(d, 0, 0, key);
  CHECK_MSG(d.p(0).hand.weapon == static_cast<int>(weapon), item);
}

struct Gun {
  const char* item;
  int key;
  sv::SqWeapon weapon;
  sv::SqAmmo ammo;
  const char* lent;
};
constexpr Gun kGuns[] = {
    {"weapon_shotgun", 2, sv::SqWeapon::shotgun, sv::SqAmmo::shells, "luger"},
    {"weapon_supershotgun", 3, sv::SqWeapon::super_shotgun, sv::SqAmmo::shells, "mp40"},
    {"weapon_machinegun", 4, sv::SqWeapon::machinegun, sv::SqAmmo::bullets, "fg42"},
    {"weapon_chaingun", 5, sv::SqWeapon::chaingun, sv::SqAmmo::bullets, "venom"},
    {"weapon_grenadelauncher", 6, sv::SqWeapon::grenade_launcher, sv::SqAmmo::grenades, "grenade"},
    {"weapon_rocketlauncher", 7, sv::SqWeapon::rocket_launcher, sv::SqAmmo::rockets, "panzerfaust"},
    {"weapon_hyperblaster", 8, sv::SqWeapon::hyperblaster, sv::SqAmmo::cells, "tesla"},
};

}  // namespace

TEST(each_place_takes_the_lenders_thing) {
  sv::lend_things("rtcw", &kSample);
  const sv::SqLent* lent = sv::sq_lent("rtcw");
  CHECK(lent != nullptr && sv::sq_lent("q1") == nullptr && sv::sq_lent("") == nullptr);
  if (lent == nullptr) return;
  for (const Gun& g : kGuns) {
    const sv::SqLentArm* a = sv::sq_lent_arm(lent, static_cast<int>(g.weapon));
    CHECK_MSG(a != nullptr && a->row->name == g.lent, g.lent);
  }
  CHECK(sv::sq_lent_arm(lent, static_cast<int>(sv::SqWeapon::blaster))->row->name == "knife");
  for (const auto w : {sv::SqWeapon::railgun, sv::SqWeapon::bfg, sv::SqWeapon::hand_grenade})
    CHECK(sv::sq_lent_arm(lent, static_cast<int>(w)) == nullptr);
  // Every item once, by the lender's model; the weapons in the hand after those the server tells.
  const auto named = [&](std::string_view from, bool told) {
    const auto looks =
        told ? lent->told_looks() : std::span<const shooters_edge::profiles::Look>(lent->looks);
    for (const auto& l : looks)
      if (l.from == from) return std::string(l.to);
    return std::string();
  };
  CHECK(named("models/weapons/g_shotg/tris.md2", true) == row("luger").lies);
  CHECK(named("models/weapons/v_shotg/tris.md2", true).empty());
  CHECK(named("models/weapons/v_shotg/tris.md2", false) == row("luger").held);
}

// A fire run's shots are spread over its steps and add up, and a window reads each once.
TEST(a_run_holds_its_rounds_and_a_window_sees_each) {
  sv::lend_things("rtcw", &kSample);
  const sv::SqLent& lent = *sv::sq_lent("rtcw");
  for (int w = 0; w < sv::kSqWeaponCount; w++) {
    const sv::SqLentArm* a = sv::sq_lent_arm(&lent, w);
    if (a == nullptr) continue;
    const std::string name(a->row->name);
    int all = 0;
    for (int f = 0; f < a->run; f++) all += sv::sq_lent_shots(*a, f);
    CHECK_MSG(a->run >= 2 && all == a->rounds, name);
    const double pace = 0.1 * a->run / a->rounds;
    CHECK_MSG(std::fabs(pace - static_cast<double>(a->row->refire_s)) < 0.03,
              name + " fires each " + std::to_string(pace) + " s");
    const int first = sv::kSqWeapons[w].last_activate + 1;
    int seen = 0, before = -1;
    for (int round = 0; round < 3; round++)
      for (int f = 1; f <= a->run; f++) {
        seen += sv::sq_lent_shots_seen(lent, w, before, first + f);
        before = first + f;
      }
    CHECK_MSG(seen == 3 * a->rounds, name + " " + std::to_string(seen));
  }
}

TEST(each_fires_at_the_lenders_pace_for_its_rounds) {
  for (const Gun& g : kGuns) {
    auto d = stage();
    arm(*d, g.item, g.key, g.weapon);
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = 200;
    const double began = d->s().level_time;
    while (d->s().level_time < began + 6) tick(*d, sh::kButtonAttack, -60);
    const int spent = 200 - ammo(d->p(0).body, g.ammo);
    const double due = 6 / static_cast<double>(row(g.lent).refire_s);
    CHECK_MSG(
        std::fabs(spent - due) <= std::max(2.0, due * 0.05),
        std::string(g.lent) + " spent " + std::to_string(spent) + " of " + std::to_string(due));
  }
}

TEST(a_round_does_its_damage_and_a_death_names_the_weapon) {
  auto d = stage();
  CHECK(d->p(0).hand.weapon == static_cast<int>(sv::SqWeapon::shotgun));  // the pistol at a spawn
  CHECK(ammo(d->p(0).body, sv::SqAmmo::shells) == 32);
  d->at[1] = {-550, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  const float before = d->p(1).health;
  for (int i = 0; i < 12 && d->p(1).health >= before; i++) tick(*d, sh::kButtonAttack);
  CHECK_MSG(before - d->p(1).health == row("luger").damage,
            std::to_string(before - d->p(1).health));
  CHECK(ge::classic::lent_death_line(row("luger"), "Ben", "Ana", false) ==
        "Ben was shot by Ana's Luger.");
}

// The knife cuts after its swing, whom it reaches, and nobody a step further off.
TEST(a_knife_cuts_whom_it_reaches) {
  for (const float off : {40.0f, 80.0f}) {
    auto d = stage();
    for (int i = 0; i < 90; i++) tick(*d, 0, 0, 1);
    CHECK(d->p(0).hand.weapon == static_cast<int>(sv::SqWeapon::blaster));
    d->at[1] = {-600 + off, 0, 24};
    for (int i = 0; i < 10; i++) tick(*d, 0);
    const float before = d->p(1).health;
    for (int i = 0; i < 40; i++) tick(*d, sh::kButtonAttack);
    CHECK_MSG((d->p(1).health < before) == (off < 60), std::to_string(d->p(1).health));
    CHECK(std::fmod(before - d->p(1).health, row("knife").damage) == 0);
  }
}

// Every hit names the lent weapon by its own number, and nothing of Quake II's own stands for it.
TEST(each_hit_is_told_by_the_lenders_number) {
  const auto told = [](const Gun& g, sh::Vec3f ben, float pitch, gc::ShotEnd end) {
    auto d = stage();
    arm(*d, g.item, g.key, g.weapon);
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = 5;
    d->at[1] = ben;
    for (int i = 0; i < 20; i++) tick(*d, 0);
    const int64_t before = d->s().out.events_total;
    int64_t seen = before;
    int found = 0;
    const std::string name = gc::told_name("rtcw", end, row(g.lent).told);
    for (int i = 0; i < 400; i++) {  // a grenade lies seconds before it bursts
      d->p(1).health = 100;
      tick(*d, i < 20 ? sh::kButtonAttack : 0, pitch);
      const std::vector<sv::NetEvent>& ev = d->s().out.events;
      const int64_t first = d->s().out.events_total - static_cast<int64_t>(ev.size());
      for (size_t k = 0; k < ev.size(); k++) {
        if (first + static_cast<int64_t>(k) < seen) continue;
        CHECK_MSG(!ev[k].text.starts_with("te_gunshot") && !ev[k].text.ends_with("explosion"),
                  ev[k].text);
        if (gc::told_shot(ev[k].text).end == gc::ShotEnd::none) continue;
        CHECK_MSG(ev[k].text == name, ev[k].text);
        if (end != gc::ShotEnd::flesh)  // the floor
          CHECK_MSG(ev[k].values[2] > 0.9f, name + " faces another way");
        found++;
      }
      seen = d->s().out.events_total;
    }
    CHECK_MSG(found > 0, name);
  };
  const sh::Vec3f near{-550, 0, 24}, away{600, 0, 24};
  told(kGuns[0], near, 0, gc::ShotEnd::flesh);
  told(kGuns[0], away, 30, gc::ShotEnd::wall);
  told(kGuns[4], away, 10, gc::ShotEnd::burst);
  told(kGuns[5], away, 10, gc::ShotEnd::burst);
}

TEST(what_flies_carries_the_lenders_numbers) {
  for (const Gun& g : {kGuns[4], kGuns[5]}) {
    auto d = stage();
    arm(*d, g.item, g.key, g.weapon);
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = 5;
    const gc::LentArm& a = row(g.lent);
    const sv::Q2Missile* flew = nullptr;
    for (int i = 0; i < 20 && flew == nullptr; i++) {
      tick(*d, sh::kButtonAttack);
      for (const sv::Q2Missile& m : d->s().missiles)
        if (m.live) flew = &m;
    }
    CHECK_MSG(flew != nullptr, g.lent);
    if (flew == nullptr) continue;
    CHECK_MSG(std::fabs(flew->velocity.x - a.speed) < 12, std::to_string(flew->velocity.x));
    CHECK_MSG(flew->radius_damage == static_cast<int>(a.splash), g.lent);
  }
}

TEST(an_arc_holds_whom_it_reaches) {
  for (const float off : {300.0f, 900.0f}) {
    auto d = stage();
    arm(*d, "weapon_hyperblaster", 8, sv::SqWeapon::hyperblaster);
    d->at[1] = {-600 + off, 0, 24};
    for (int i = 0; i < 20; i++) tick(*d, 0);
    const float before = d->p(1).health;
    for (int i = 0; i < 24; i++) tick(*d, sh::kButtonAttack);
    CHECK_MSG((d->p(1).health < before) == (off < 640), std::to_string(d->p(1).health));
  }
}

// The flamethrower in the arc's place: its fire touches him, then he burns on by himself.
TEST(a_fire_burns_on_after_it) {
  std::vector<gc::LentArm> arms(kSample.arms.begin(), kSample.arms.end());
  gc::LentArm* fire = nullptr;
  for (gc::LentArm& a : arms) {
    if (a.name == "tesla") a.name = "none";
    if (a.name == "flamethrower") a.name = "tesla", fire = &a;
  }
  CHECK(fire != nullptr);
  gc::LentThings things = kSample;
  things.arms = arms;
  auto d = stage("rtcw", &things);
  arm(*d, "weapon_hyperblaster", 8, sv::SqWeapon::hyperblaster);
  d->at[1] = {-450, 0, 24};
  d->p(1).health = 400;
  d->p(1).body.health = d->p(1).body.max_health = 400;  // none of it over the full, to drain
  for (int i = 0; i < 20; i++) tick(*d, 0);
  const float before = d->p(1).health;
  double until = d->s().level_time + 1.2;
  while (d->s().level_time < until) tick(*d, sh::kButtonAttack);
  until += 1.2;  // the last of the stream flown out
  while (d->s().level_time < until) tick(*d, 0);
  const float after = d->p(1).health;
  CHECK_MSG(after < before - 40, std::to_string(after));
  until += 1;
  while (d->s().level_time < until) tick(*d, 0);
  CHECK_MSG(d->p(1).health < after, std::to_string(d->p(1).health));
  until += 4;
  while (d->s().level_time < until) tick(*d, 0);
  const float out = d->p(1).health;
  until += 1;
  while (d->s().level_time < until) tick(*d, 0);
  CHECK_MSG(d->p(1).health == out && out > 0, std::to_string(out));
}

TEST(items_give_the_lenders_amounts_up_to_its_most) {
  sv::lend_things("rtcw", &kSample);
  sv::SqBody b = sv::sq_new_body();
  sv::sq_lent_body(b, *sv::sq_lent("rtcw"));
  const auto take = [&b](const char* item) {
    return sv::sq_pick_up(sv::sq_item(item), b, true, 0, 0);
  };
  CHECK(ammo(b, sv::SqAmmo::shells) == 32);
  CHECK(take("ammo_shells") && ammo(b, sv::SqAmmo::shells) == 64);
  for (int i = 0; i < 20; i++) take("ammo_shells");
  CHECK(!take("ammo_shells") && ammo(b, sv::SqAmmo::shells) == 210);
  CHECK(take("ammo_bullets") && ammo(b, sv::SqAmmo::bullets) == 40);
  CHECK(take("item_armor_jacket") && b.armour_count == 20);
  CHECK(sv::sq_lent_share(b) == 0.5f);
  CHECK(take("item_armor_combat") && b.armour_count == 90);
  CHECK(!take("item_armor_body") && !take("item_armor_shard"));
  b.health = 60;
  CHECK(take("item_health_small") && b.health == 72);
  CHECK(take("item_health") && b.health == 94);
  CHECK(take("item_health_large") && b.health == 100);
  CHECK(!take("item_health"));
  // What is not lent stays the game's.
  sv::SqBody game = sv::sq_new_body();
  for (const char* item : {"ammo_rockets", "ammo_slugs", "item_health_mega"}) {
    CHECK_MSG(take(item) && sv::sq_pick_up(sv::sq_item(item), game, true, 0, 0), item);
    for (const sv::SqAmmo a : {sv::SqAmmo::rockets, sv::SqAmmo::slugs})
      CHECK_MSG(ammo(b, a) == ammo(game, a), item);
  }
}

// With nothing lent the rules are the game's own, whatever is worn.
TEST(nothing_lent_changes_nothing) {
  sv::lend_things("rtcw", nullptr);
  if (sv::lent_things("rtcw") != nullptr) return;  // the lender's own module is built in
  auto d = stage("rtcw", nullptr);
  CHECK(d->s().lent == nullptr);
  CHECK(d->p(0).hand.weapon == static_cast<int>(sv::SqWeapon::blaster));
}
