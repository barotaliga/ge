// Quake's monster roster (games/q1/defs/q1_monster_kinds.hpp): one row a kind, read by the
// campaign's spawns and by Quake II's rules wearing Quake's monsters. The campaign at work is held
// by shooters_edge_campaign_rules_test.cpp and the lab digests; here, the rows and their readers.
//
// ge:summary Tests Quake's monster roster: lookups, rows, pain, Quake II's rows built from it
// ge:keywords q1 monsters roster monster-kinds test cr_monsters remix
// ge:skill testing shooter
#include <cmath>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_mind.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"

namespace gc = ge::classic;

namespace {

const gc::roster::Kind* q2_row(std::string_view classname) {
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (classname == k.classname) return &k;
  return nullptr;
}

TEST(every_campaign_kind_has_one_row_and_the_marksman_is_the_brute) {
  CHECK(std::size(gc::kQ1Monsters) == 13);
  for (const gc::Q1MonsterKind& k : gc::kQ1Monsters) CHECK(gc::q1_monster(k.classname) == &k);
  CHECK(gc::q1_monster("monster_ogre_marksman") == gc::q1_monster("monster_ogre"));
  CHECK(gc::q1_monster("monster_soldier") == nullptr);
}

TEST(a_row_holds_its_numbers_its_body_and_its_frames) {
  const gc::Q1MonsterKind& shambler = *gc::q1_monster("monster_shambler");
  CHECK(shambler.health == 600 && shambler.gib == -60 && shambler.blast_share == 0.5f);
  CHECK(shambler.maxs[2] == 64 && shambler.missile.first == 65 && !shambler.leap.set());
  CHECK(gc::q1_monster("monster_wizard")->body == gc::Q1Body::flies);
  CHECK(gc::q1_monster("monster_fish")->body == gc::Q1Body::swims);
  CHECK(gc::q1_monster("monster_fish")->gib <= gc::kQ1NeverGibbed);
  CHECK(gc::q1_sight_count(*gc::q1_monster("monster_enforcer")) == 4);
  CHECK(gc::q1_sight_count(*gc::q1_monster("monster_fish")) == 0);
}

TEST(pain_reads_the_rows) {
  using shooters_edge::server::q1_mind::pain_of;
  CHECK(pain_of("monster_ogre_marksman").wait == 1.5f && pain_of("monster_ogre").frames == 4);
  CHECK(pain_of("monster_shalrath").wait == 3 && pain_of("monster_zombie").frames == 0);
  CHECK(pain_of("monster_army").wait == 1 && pain_of("monster_army").frames == 3);
  CHECK(pain_of("monster_tarbaby").wait == 0 && pain_of("monster_soldier").wait == 0);
}

TEST(each_frame_of_a_stride_carries_it_as_far_as_measured) {
  const gc::Q1MonsterKind& dog = *gc::q1_monster("monster_dog");
  CHECK(gc::q1_step(dog, true, 48) == 16 && gc::q1_step(dog, true, 52) == 64);
  CHECK(gc::q1_step(dog, false, 80) == 8);  // it walks evenly
  // The mean the rules that move a body evenly read is its own strides'.
  for (const gc::Q1MonsterKind& k : gc::kQ1Monsters)
    for (const bool runs : {false, true}) {
      const gc::Q1Frames& r = runs ? k.run_frames : k.walk_frames;
      float all = 0;
      for (int f = static_cast<int>(r.first); f <= static_cast<int>(r.last); f++)
        all += gc::q1_step(k, runs, static_cast<float>(f));
      const float mean = all / (r.last - r.first + 1);
      CHECK_MSG(std::fabs(mean - (runs ? k.run : k.walk)) < 0.01f, std::string(k.classname));
    }
}

TEST(quake_ii_s_rows_of_quake_s_kinds_are_the_roster_s) {
  for (const gc::Q1MonsterKind& k : gc::kQ1Monsters) {
    const gc::roster::Kind* r = q2_row(k.classname);
    CHECK(r != nullptr);
    if (r == nullptr) continue;
    CHECK(r->health == static_cast<int>(k.health));
    CHECK(r->walk == k.walk * 10 && r->run == k.run * 10);
    CHECK(std::string_view(r->model) == k.model && std::string_view(r->name) == k.name);
    CHECK(r->maxs.z == k.maxs[2] && r->flies == (k.body == gc::Q1Body::flies));
  }
  CHECK(q2_row("monster_fish")->gib == gc::roster::kNoGib);
  CHECK(std::string_view(q2_row("monster_fish")->sight) == "fish/idle.wav");
  CHECK(std::string_view(q2_row("monster_ogre_marksman")->model) == "progs/ogre.mdl");
}

}  // namespace
