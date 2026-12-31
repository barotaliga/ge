// Quake's items coming back clocked off the pickups heard (games/q1/client/q1_items_back.hpp): the
// rules' times by kind and deathmatch, a pickup matched to its item gone, and what is never
// clocked.
//
// ge:summary Tests Quake's items-back clock off pickups heard on a recording or a classic server
// ge:keywords q1 qw r_respawns item-back pickup respawn-time q1_clock_items_back deathmatch
// ge:skill testing shooter
#include "check.hpp"
#include "shooters_edge/games/q1/client/q1_items_back.hpp"

namespace cl = shooters_edge::client;

namespace {

constexpr int kArmor = 50, kMega = 51;

// A QuakeWorld stream under `deathmatch` with a red armor (entity 50) and a megahealth (51)
// lying, read once at 10 s.
cl::DemoState lying_items(const char* deathmatch) {
  cl::DemoState s;
  s.format = cl::DemoFormat::client;
  s.levels = 1;
  s.serverinfo = {{"deathmatch", deathmatch}};
  s.models = {"", "maps/dm2.bsp", "progs/armor.mdl", "maps/b_bh100.bsp"};
  s.sounds = {"", "items/armor1.wav", "items/r_item2.wav"};
  s.entities.resize(64);
  s.entities[kArmor].model = 2;
  s.entities[kArmor].skin = 2;
  s.entities[kArmor].origin = {100, 200, 24};
  s.entities[kMega].model = 3;
  s.entities[kMega].origin = {-300, 0, 24};
  s.entities[kArmor].present = s.entities[kMega].present = true;
  s.time = 10;
  cl::q1_clock_items_back(s);
  return s;
}

// The next frame at `t`: entity `gone` no longer in the list, sound `sound` heard at `at`.
void take(cl::DemoState& s, int gone, int sound, cl::sh::Vec3f at, double t) {
  s.entities[static_cast<size_t>(gone)].present = false;
  s.started.clear();
  cl::DemoSound d;
  d.sound = sound;
  d.origin = at;
  s.started.push_back(d);
  s.time = t;
  cl::q1_clock_items_back(s);
}

}  // namespace

TEST(q1_items_come_back_by_the_rules_times) {
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::armor, 1) == 20);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::weapon, 1) == 30);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::ammo, 3) == 15);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::ammo, 2) == 0);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::quad, 2) == 60);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::ring, 1) == 300);
  CHECK(cl::q1_item_back_s(cl::Q1ItemKind::health, 0) == 0);
  CHECK(cl::q1_item_kind("maps/b_bh100.bsp") == cl::Q1ItemKind::none);
  CHECK(cl::q1_pickup_kind("weapons/lock4.wav") == cl::Q1ItemKind::ammo);
}

TEST(a_pickup_heard_by_the_item_gone_clocks_it_back) {
  cl::DemoState s = lying_items("1");
  take(s, kArmor, 1, {110, 190, 24}, 10.5);
  CHECK(s.items_back.size() == 1);
  CHECK(s.items_back[0].entity == kArmor && s.items_back[0].model == 2 &&
        s.items_back[0].skin == 2 && s.items_back[0].at == 30.5);
  // Lying again before its time (a seek, a rule of the server's own): no longer due.
  s.entities[kArmor].present = true;
  s.started.clear();
  s.time = 12;
  cl::q1_clock_items_back(s);
  CHECK(s.item_watch.lying[kArmor].back_at == 0);
}

TEST(what_is_never_clocked_back) {
  // Gone with no pickup heard: out of view, not taken.
  cl::DemoState out = lying_items("1");
  take(out, kArmor, 0, {110, 190, 24}, 10.5);
  CHECK(out.items_back.empty());
  // A pickup far from the item, a megahealth, the old rules, a game alone, a server that tells.
  cl::DemoState far = lying_items("1");
  take(far, kArmor, 1, {900, 900, 24}, 10.5);
  CHECK(far.items_back.empty());
  cl::DemoState mega = lying_items("1");
  take(mega, kMega, 2, {-300, 10, 24}, 10.5);
  CHECK(mega.items_back.empty());
  cl::DemoState old = lying_items("2");
  take(old, kArmor, 1, {110, 190, 24}, 10.5);
  CHECK(old.items_back.empty());
  cl::DemoState alone = lying_items("1");
  alone.format = cl::DemoFormat::single;
  alone.game_type = 0;
  take(alone, kArmor, 1, {110, 190, 24}, 10.5);
  CHECK(alone.items_back.empty());
  cl::DemoState told = lying_items("1");
  told.items_told = true;
  take(told, kArmor, 1, {110, 190, 24}, 10.5);
  CHECK(told.items_back.empty());
}
