// Quake II's monsters' pains and deaths as data: the pain table's rule on the server's random
// numbers and each kind's death run and cry on the same (the tables themselves are
// q2_monster_pain_rules.hpp and q2_monster_deaths.hpp, which any rules read).
//
// ge:summary Quake II's monsters' pain and death runs and cries by kind, blow, skill and lift
// ge:keywords q2 monsters pain death pain-animation pain-sound death-sound nightmare knocked-up
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/games/q2/server/q2_monster_pain.hpp"

#include <algorithm>
#include <cstdint>

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

using gc::q2_pain::PainBand;
using gc::q2_pain::PainRule;
using gc::q2_pain::PainRun;
using gc::q2_pain::rule_of;

double draw(ge::core::Rng& rng) { return ge::core::next(rng); }

}  // namespace

bool monster_pain_known(std::string_view classname) { return rule_of(classname) != nullptr; }

const char* pain_class(const gc::roster::Kind& k) {
  if (rule_of(k.classname) != nullptr) return k.classname;
  if (gc::q2_death::rule_of(k.classname) != nullptr) return k.classname;
  return gc::roster::looks_like(k);
}

gc::PainChoice monster_pain(std::string_view classname, int damage, int skill, float up, int frame,
                            int first, bool act_pain, bool waiting, ge::core::Rng& rng) {
  return gc::q2_pain::pain(classname, damage, skill, up, frame, first, act_pain, waiting,
                           [&] { return draw(rng); });
}

gc::q2_death::DeathChoice monster_death(std::string_view classname, int damage,
                                        ge::core::Rng& rng) {
  return gc::q2_death::choose(classname, damage, [&] { return draw(rng); });
}

void monster_pain_sounds(std::string_view classname, void (*add)(void*, const char*), void* to) {
  if (const gc::q2_pain::PainRule* r = rule_of(classname)) {
    for (const char* s : r->sounds)
      if (s != nullptr) add(to, s);
    for (const gc::q2_pain::PainBand& b : r->bands)
      for (const gc::q2_pain::PainRun& run : b.runs)
        if (run.sound != nullptr) add(to, run.sound);
  }
  for (int n = 0; const char* c = gc::q2_death::cry(classname, n); n++) add(to, c);
}

}  // namespace shooters_edge::server
