// HOW HARD THE CAMPAIGNS' MONSTERS ARE (classic/monster_might.hpp, each game's `defs/`): the
// numbers Quake's and Quake II's tables come to off their attacks, held here so that a change to an
// attack is seen to change them; a lent monster's off its row; and classic remix's map text with
// `cr_monsters_match`: for every pairing the health of the one replaced and the factor that brings
// the guest's damage a second to its, nothing of it for the played game's own or with the setting
// off, and a zombie's own health kept.
//
// ge:summary Test: monsters' health and damage a second, and remixed ones made as hard
// ge:keywords test monster-might cr_monsters_match match_might monster-balance remix q1_might
// ge:keywords q2_might
// ge:skill classic shooter testing
#include "shooters_edge/classic/monster_might.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/labs/lent_monsters_sample.hpp"
#include "shooters_edge/profiles/monster_lands.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace cl = shooters_edge::client;

namespace {

bool near(float a, float b, float within = 0.06f) { return std::fabs(a - b) <= within; }

std::string one(std::string_view classname) {
  return "{\n\"classname\" \"" + std::string(classname) + "\"\n}\n";
}

struct Told {
  std::string name, was;
  float health = 0, harm = 0;  // 0: not told
};
Told told(std::string_view classname, std::string_view played, std::string_view to, bool match) {
  std::string out, error;
  CHECK_MSG(cl::remix_monsters(one(classname), played, to, out, nullptr, error, nullptr, match),
            error);
  std::vector<ge::quakec::EntityBlock> blocks;
  CHECK(ge::quakec::parse_entity_text(out.c_str(), blocks, error) && blocks.size() == 1);
  Told t;
  for (const auto& [k, v] : blocks[0].pairs) {
    if (k == "classname") t.name = v;
    if (k == "was") t.was = v;
    if (k == gc::kMatchHealthKey) t.health = std::strtof(v.c_str(), nullptr);
    if (k == gc::kMatchHarmKey) t.harm = std::strtof(v.c_str(), nullptr);
  }
  return t;
}

// `harm` brings as much of `now`'s damage to the player as `was`'s, or is as much as a hit may be.
bool as_hard(float harm, const gc::MonsterMight& now, const gc::MonsterMight& was) {
  const float want = was.harm * pf::monster_lands(was.name);
  const float got = harm * now.harm * pf::monster_lands(now.name);
  return near(got, want, 0.02f) || (near(harm, pf::kHardestMatch, 0.0001f) && got < want);
}

}  // namespace

TEST(a_guest_whose_shots_all_land_hits_for_less) {
  // A sniper in a flyer's place: nearly all it fires lands, hardly any of the flyer's bolts do.
  gc::MonsterMight sniper{"ai_sniper", {1, 1, 1, 1}, 30, false};
  const gc::MonsterMight flyer = pf::monster_might("monster_flyer");
  CHECK(near(pf::match_guest(sniper, flyer, 1).harm, flyer.harm / 30 * 0.14f / 0.67f, 0.001f));
  CHECK(pf::monster_lands("monster_knight") == pf::kLandsUsually);
  // A rocket now and then in place of one that never stops: twice its points and no more.
  const gc::MonsterMatch m =
      pf::match_guest(pf::monster_might("monster_chick"), pf::monster_might("monster_shalrath"), 1);
  CHECK(m.harm == pf::kHardestMatch);
}

TEST(the_tables_come_to_these_numbers) {
  struct Row {
    std::string_view name;
    float health, harm;
  };
  constexpr Row kRows[] = {
      {"monster_army", 30, 20.0f},       {"monster_dog", 25, 20.3f},
      {"monster_ogre", 200, 55.0f},      {"monster_ogre_marksman", 200, 55.0f},
      {"monster_enforcer", 80, 33.3f},   {"monster_shambler", 600, 38.8f},
      {"monster_soldier", 30, 40.0f},    {"monster_infantry", 100, 11.7f},
      {"monster_gunner", 175, 68.1f},    {"monster_tank", 750, 41.9f},
      {"monster_gladiator", 400, 40.0f}, {"monster_flyer", 50, 7.3f},
  };
  for (const Row& r : kRows) {
    const gc::MonsterMight m = pf::monster_might(r.name);
    CHECK_MSG(m.health[0] == r.health && m.health[3] == r.health, std::string(r.name));
    CHECK_MSG(near(m.harm, r.harm), std::string(r.name) + " " + std::to_string(m.harm));
  }
  CHECK(pf::monster_might("light").health[1] == 0);
  // Everyone who plays a part is in a table, and hurts.
  for (const auto rows : {std::span<const gc::PlaysPart>(gc::kQ1MonsterParts),
                          std::span<const gc::PlaysPart>(gc::kQ2MonsterParts)})
    for (const gc::PlaysPart& p : rows) {
      const gc::MonsterMight m = pf::monster_might(p.classname);
      CHECK_MSG(m.health[1] > 0 && m.harm > 0, std::string(p.classname));
    }
}

TEST(a_lent_monsters_might_is_read_off_its_row) {
  constexpr gc::LentAttack kAttacks[] = {
      // Ten rounds of 8, 0.1 s apart, between half a second and 0.6 s: 80 in 2 s.
      {.strike = gc::LentStrike::rounds,
       .shots = 10,
       .windup_s = 0.5f,
       .recover_s = 0.6f,
       .damage = 8},
      // A blow of 10 to 30 in a second.
      {.strike = gc::LentStrike::blow,
       .windup_s = 0.4f,
       .recover_s = 0.6f,
       .damage = 10,
       .damage_most = 30},
      {.strike = gc::LentStrike::burst, .windup_s = 1},  // a gesture: no attack
  };
  gc::LentMonster k;
  k.name = "one";
  k.attacks = kAttacks;
  k.health = {20, 30, 40, 50};
  const gc::MonsterMight m = gc::lent_might(k);
  CHECK(near(m.harm, (40.0f + 20.0f) / 2, 0.001f));
  CHECK(gc::match_might(pf::monster_might("monster_army"), m, 3).health == 50);
  CHECK(near(gc::match_might(pf::monster_might("monster_army"), m, 3).harm, 1.5f));
}

TEST(every_monster_in_anothers_place_is_told_to_be_as_hard) {
  int pairs = 0;
  const auto check = [&](std::string_view played, std::string_view to,
                         std::span<const gc::PlaysPart> own) {
    for (const gc::PlaysPart& p : own) {
      const Told t = told(p.classname, played, to, true);
      if (t.name == p.classname) {  // nobody there plays its part
        CHECK_MSG(t.health == 0 && t.harm == 0, std::string(p.classname));
        continue;
      }
      pairs++;
      const gc::MonsterMight was = pf::monster_might(p.classname), now = pf::monster_might(t.name);
      CHECK_MSG(t.health == was.health[1], std::string(p.classname));
      CHECK_MSG(as_hard(t.harm, now, was), std::string(p.classname));
      const Told off = told(p.classname, played, to, false);
      CHECK_MSG(off.name == t.name && off.health == 0 && off.harm == 0, std::string(p.classname));
    }
  };
  check("q1", "q2", gc::kQ1MonsterParts);
  check("q2", "q1", gc::kQ2MonsterParts);
  CHECK(pairs > 25);
  // The played game's own, in its own maps and in another's, are nobody's guests.
  CHECK(told("monster_army", "q1", "q1", true).harm == 0);
  CHECK(told("monster_soldier", "q1", "q1", true).harm == 0);
  // Another game's map keeping its own monsters: as hard as the played game's they stand for.
  const Told kept = told("monster_soldier", "q1", "q2", true);
  CHECK(kept.name == "monster_soldier" && kept.health == 30);
  CHECK(near(kept.harm, 0.5f * 0.16f / 0.065f));
  // Quake's zombie is whole again after every hit: what it may be given back before it stays down.
  const Told ghoul = told("monster_parasite", "q2", "q1", true);
  CHECK(ghoul.name == "monster_zombie" &&
        ghoul.health == pf::monster_might("monster_parasite").health[1] && ghoul.harm > 0);
}

TEST(a_lent_monster_is_told_to_be_as_hard_as_the_one_it_stands_for) {
  shooters_edge::server::lend_monsters("rtcw", &shooters_edge::labs::kSampleLentMonsters);
  const gc::LentMonster& row =
      *gc::lent_monster(shooters_edge::labs::kSampleLentMonsters, "ai_soldier");
  for (const std::string_view played : {"q1", "q2"}) {
    const Told t = told("monster_army", played, "rtcw", true);
    CHECK(t.name == pf::kLentMonster && !t.was.empty());
    const gc::MonsterMight was = pf::monster_might(t.was);
    CHECK(t.health == was.health[1]);
    CHECK(as_hard(t.harm, gc::lent_might(row), was));
    CHECK(told("monster_army", played, "rtcw", false).harm == 0);
  }
  shooters_edge::server::lend_monsters("rtcw", nullptr);
}

TEST(the_setting_is_told_to_who_joins_when_it_is_off) {
  using Pairs = std::vector<std::pair<std::string, std::string>>;
  CHECK(cl::RemixSettings{}.monsters_match);
  CHECK(cl::remix_told(Pairs{{"cr_enabled", "1"}}).monsters_match);
  CHECK(!cl::remix_told(Pairs{{"cr_monsters_match", "0"}}).monsters_match);
  cl::RemixFiles r;
  r.played = "q1";
  r.state.on = true;
  const auto says = [&] {
    for (const std::string& line : cl::remix_info_lines(r))
      if (line == "serverinfo cr_monsters_match 0") return true;
    return false;
  };
  CHECK(!says());
  r.monsters_match = false;
  CHECK(says());
}
