// The lent monsters the tests of both campaigns put in their worlds: the sample's three
// (labs/lent_monsters_sample.hpp), one row for each way of striking that strikes whenever it can
// and stands when it can't, and one a blast does nothing to, of another side than the rest.
//
// ge:summary Test rows of lent monsters: the sample's, one for each strike, one of another side
// ge:keywords test fixture lent-monsters strikes only_strikes lentrows
// ge:skill testing shooter
#pragma once

#include <vector>

#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/labs/lent_monsters_sample.hpp"

namespace lentrows {

namespace gc = ge::classic;

// One attack and nothing else: it strikes whenever it can and stands when it can't.
inline gc::LentChoice only_strikes(const gc::LentMonster& k, const gc::LentSense& s,
                                   gc::LentMemory& m, const gc::LentRoll&) {
  m.v[0] += 1;  // how often it was asked
  gc::LentChoice c;
  c.what = gc::lent_can(k, s, 0) ? gc::LentDo::attack : gc::LentDo::hold;
  return c;
}
inline gc::LentTaken takes_no_blast(const gc::LentMonster&, const gc::LentBlow& b, gc::LentMemory&,
                                    const gc::LentRoll&) {
  return {.share = b.harm == gc::LentHarm::blast ? 0.0f : 1.0f, .flinches = false};
}

struct Striker {
  const char* name;
  gc::LentAttack attack;
};
inline constexpr Striker kStrikers[] = {
    {"blow", {.strike = gc::LentStrike::blow, .run = 3, .damage = 7, .reach = 100, .kick = 50}},
    {"rounds",
     {.strike = gc::LentStrike::rounds, .run = 3, .shots = 3, .damage = 7, .spread = 0.01f}},
    {"grenade",
     {.strike = gc::LentStrike::grenade,
      .run = 3,
      .splash = 60,
      .speed = 400,
      .rise = 100,
      .life_s = 2}},
    {"rocket",
     {.strike = gc::LentStrike::rocket, .run = 3, .damage = 5, .splash = 40, .speed = 500}},
    {"spirit",
     {.strike = gc::LentStrike::spirit,
      .run = 3,
      .damage = 7,
      .speed = 300,
      .missile = "models/s.md3"}},
    {"bolt",
     {.strike = gc::LentStrike::bolt,
      .run = 3,
      .count = 2,
      .damage = 7,
      .speed = 600,
      .missile = "models/b.md3",
      .land_sound = "b/lands.wav"}},
    {"arc",
     {.strike = gc::LentStrike::arc,
      .run = 3,
      .shots = 4,
      .every_s = 0.2f,
      .damage = 4,
      .reach = 400}},
    {"flame", {.strike = gc::LentStrike::flame, .run = 3, .shots = 10, .damage = 3, .reach = 400}},
    {"leap", {.strike = gc::LentStrike::leap, .run = 3, .damage = 7, .speed = 500, .rise = 200}},
    {"burst", {.strike = gc::LentStrike::burst, .run = 3, .splash = 200, .reach = 200}},
};

// The sample's three, one for each strike, and one a blast does nothing to.
inline const gc::LentMonsters& rows() {
  static std::vector<gc::LentMonster> all;
  static gc::LentMonsters lent;
  if (all.empty()) {
    for (const gc::LentMonster& k : shooters_edge::labs::kSampleMonsters) all.push_back(k);
    const gc::LentMonster soldier = all[0];
    for (const Striker& s : kStrikers) {
      gc::LentMonster k = soldier;
      k.name = s.name;
      k.attacks = {&s.attack, 1};
      k.health = {500, 500, 500, 500};
      k.mind = only_strikes;
      all.push_back(k);
    }
    gc::LentMonster hard = soldier;
    hard.name = "hard";
    hard.struck = takes_no_blast;
    hard.side = 1;
    all.push_back(hard);
    static constexpr gc::LentAttack kGesture{.strike = gc::LentStrike::burst,
                                             .run = 3,
                                             .fire_sound = "g/raises.wav",
                                             .blast_sound = "g/blast.wav"};
    gc::LentMonster calm = soldier;  // his one attack harms nobody
    calm.name = "gesture";
    calm.attacks = {&kGesture, 1};
    calm.mind = only_strikes;
    all.push_back(calm);
    lent.kinds = all;
  }
  return lent;
}

}  // namespace lentrows
