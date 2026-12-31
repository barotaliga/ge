// Ground Zero's bosses (gz-monsters.md § 7.5 to 7.7): what their roster rows cannot say. Each
// plays its attacks, pains and deaths by hand, a model frame a rules frame, and chooses its next
// move by its own table; between moves the base game's run carries it (q2_monsters.cpp).
//
// - **The carrier** (`monster_carrier`): a gunship that keeps 104 over its enemy. Two machine guns
//   (6 a bullet, the left gun aimed 0.2 s behind his motion, the right 0.2 s ahead), four grenades
//   a volley bent by its 0.4 s step, four rockets at once (half the time at a player each led by
//   its own time, else fanned; 2 s apart), a rail (50, 3 s apart) and three fliers launched in a
//   0.5 s sweep (the middle one a kamikaze where the pack has it) from its slots (3, 6, 6, 9 by
//   skill). In co-op it turns its rockets on a player behind or under it every 2 s. Its pains by
//   the blow (5 s apart, none at skill 3); its death the base game's boss wreck.
// - **The black widow** (`monster_widow`): walks; a blaster turret whose frame follows her enemy's
//   bearing from 100 degrees right to 70 left (each bolt held within 15 degrees of it), a charge
//   firing a bolt a frame, rails to the left, right or ahead, a kick within 100, and two stalkers
//   at a time from her slots (3, 3, 4, 6; more in co-op), their sweep of bolts first. She answers
//   a player's quad or double damage with her own multiplier, and his invulnerability with her
//   power shield or her own invulnerability, by skill. At her death she beams out and leaves her
//   legs, which burn down in blasts.
// - **Her second stage** (`monster_widow2`): a heat beam that follows where her enemy was a frame
//   before, a disruptor (a homing tracker when he has not moved off her aim), a tongue that pulls
//   him in and crunches, and stalkers at her sides after a sweep of beams. Every stalker in the
//   level dies with her; she burns down in a chain of blasts, searches the ground dead, and can
//   then be thrown apart.
//
// A boss's brood are spare bodies made with the map (q2_gz_monsters.cpp's `become`); each takes a
// slot, is not counted among the level's kills, and gives the slot back at its death. This file
// holds the deaths and the calls the game makes; the carrier and the widow are in
// q2_gz_bosses_carrier.cpp and q2_gz_bosses_widow.cpp.
//
// ge:summary Ground Zero's bosses: the deaths, beam-out and legs, and the calls the game makes
// ge:keywords q2 ground-zero rogue mission-pack boss carrier black-widow widow widow2 stalker
// ge:keywords beam-out legs boss-death
// ge:skill shooter
// ge:test tests/shooters_edge_q2_gz_bosses_test.cpp
#include "shooters_edge/games/q2/server/q2_gz_bosses_internal.hpp"

namespace shooters_edge::server::monster_ai {

using namespace detail::q2_gz_bosses;

namespace detail::q2_gz_bosses {

// ---- The deaths ----

// The widow's first stage: her beam-out on the 10th frame, her splash and her legs on the 31st;
// the legs' frames, their blasts, their end.
void widow_dies(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  const sh::Vec3f p1 = at_body(e, 13, -44, 69), p2 = at_body(e, 3, 59, 68);
  if (b.legs < 0) {
    b.dying++;
    if (b.dying == 9) {
      for (const sh::Vec3f& p : {p1, p2}) {
        NetEvent ev;
        ev.kind = EventKind::trail_effect;
        ev.to = kEveryone;
        ev.ent = map_row(m.entity);
        ev.level = map_row(m.entity);
        ev.origin = p;
        ev.text = "te_widowbeamout";
        event(s, std::move(ev));
      }
      sound(s, m.entity, "misc/bwidowbeamout.wav", 0);
    }
    if (b.dying == 30) {
      fight_effect(s, "te_widowsplash", p1);
      fight_effect(s, "te_widowsplash", p2);
      fight_effect(s, "te_boss_teleport", e.origin + sh::Vec3f{0, 0, 36});
      b.legs = 0;
      b.legs_at = s.level_time;
      e.box = false;  // the legs are not solid
    }
    return;
  }
  const double t = s.level_time - b.legs_at;
  b.legs = std::min(23, static_cast<int>(t / kStep + 0.001));
  const int tick = static_cast<int>(t / kStep + 0.001);
  if (tick == 17) {
    boom(s, at_body(e, 11.77f, -7.24f, 23.31f));
    debris(s, at_body(e, 11.77f, -7.24f, 23.31f), 2, 2, 1);
  }
  if (tick == 28) {  // 0.5 s before the end
    boom(s, at_body(e, 31, -88.7f, 10.96f));
    boom(s, at_body(e, -12.67f, -4.39f, 15.68f));
  }
  if (tick >= 33) {  // 1 s after the last frame: the end
    const sh::Vec3f a = at_body(e, -65.6f, -8.44f, 28.59f), c = at_body(e, -1.04f, -51.18f, 7.04f);
    boom(s, a);
    boom(s, c);
    debris(s, a, 2, 2, 1);
    widow_gib(s, "models/monsters/blackwidow/gib1/tris.md2", a, 1);
    widow_gib(s, "models/monsters/blackwidow/gib2/tris.md2", a, 1);
    widow_gib(s, "models/monsters/blackwidow/gib1/tris.md2", c, 1);
    widow_gib(s, "models/monsters/blackwidow/gib2/tris.md2", c, 1);
    widow_gib(s, "models/monsters/blackwidow/gib3/tris.md2", c, 1);
    e.gone = true;
  }
}

// The dead search's frames after the chain: 104..118 once, 105..118 three times, then 119..125.
constexpr int kDeadFrames = 15 + 14 * 3 + 7;
int dead_frame(int n) {
  if (n < 15) return 104 + n;
  if (n < 15 + 14 * 3) return 105 + (n - 15) % 14;
  return std::min(125, 119 + (n - 15 - 14 * 3));
}

void blast2(Q2Server& s, sh::Vec3f at) {
  boom(s, at);
  debris(s, at, 1, 3, 2);
}

// The second stage: her blasts by death frame, the chain of thirteen, the dead search, the settle.
void widow2_dies(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  const int n = ++b.dying;  // 1 on the death's first frame
  const sh::Vec3f p29 = at_body(e, -20.11f, -1.11f, 40.76f);
  switch (n) {
    case 3:
      blast2(s, at_body(e, 23.74f, -37.67f, 76.96f));
      break;
    case 6:
      blast2(s, at_body(e, -20.49f, 36.92f, 73.52f));
      break;
    case 18:
      blast2(s, at_body(e, 2.11f, -0.05f, 92.2f));
      break;
    case 25:
      blast2(s, at_body(e, -28.04f, -35.57f, -77.56f));
      break;
    case 29:
    case 34:
    case 38:
      blast2(s, p29);
      break;
    case 30: {  // the leg
      const sh::Vec3f a = at_body(e, -31.89f, -47.86f, 67.02f),
                      c = at_body(e, -44.9f, -82.14f, 54.72f);
      boom(s, a, "te_explosion1_big");
      widow_gib(s, "models/monsters/blackwidow2/gib2/tris.md2", a, 2);
      boom(s, c);
      widow_gib(s, "models/monsters/blackwidow2/gib1/tris.md2", c, 3);
      debris(s, a, 1, 1, 2);
      debris(s, c, 1, 1, 2);
      break;
    }
    default:
      break;
  }
  if (n >= 44 && n <= 56) {  // the chain: a step each 0.1 s
    const int k = n - 43;
    float u = 24 + float(random01(s)) * 15;
    if (k <= 8) u += 24 + float(random01(s)) * 31;
    constexpr float kAt[8][2] = {{-24, -24}, {24, 24}, {24, -24}, {-24, 24},
                                 {-48, -48}, {48, 48}, {-48, 48}, {48, -48}};
    if (k <= 8) {
      const sh::Vec3f at = e.origin + sh::Vec3f{kAt[k - 1][0], kAt[k - 1][1], u};
      boom(s, at, k % 2 == 1 ? "te_explosion1" : "te_explosion1_np");
      if (k == 2 || k == 8) debris(s, at, 2, 2, 2);
      if (k == 4) debris(s, at, 1, 5, 2);
      if (k == 6) {
        const sh::Vec3f arm = at_body(e, 65.76f, 17.52f, 7.56f);
        boom(s, arm, "te_explosion1_big");
        debris(s, arm, 0, 2, 2);
      }
      if (k == 7) {
        const sh::Vec3f arm = at_body(e, 65.76f, 17.52f, 7.56f);
        widow_gib(s, "models/monsters/blackwidow2/gib4/tris.md2", arm, 2);
        debris(s, arm, 1, 0, 2);
      }
    } else if (k <= 12) {
      constexpr float kDiag[4][2] = {{18, 18}, {-18, -18}, {18, -18}, {-18, 18}};
      const sh::Vec3f at = e.origin + sh::Vec3f{kDiag[k - 9][0], kDiag[k - 9][1], 48};
      boom(s, at, "te_explosion1_big");
      if (k == 9) debris(s, at, 1, 5, 2);
    } else {
      const sh::Vec3f at = e.origin + sh::Vec3f{0, 0, u};
      boom(s, at);
      debris(s, at, 1, 4, 3);
    }
  }
  if (n == 57 + kDeadFrames) {  // settled: a body that can be thrown apart
    e.mins = {-70, -70, 0};
    e.maxs = {70, 70, 80};
    e.box = true;
    m.falling = false;
  }
}

// The spare bodies' first class for each boss.
const char* brood_class(Who w) { return w == Who::carrier ? kFlyer : kStalker; }

}  // namespace detail::q2_gz_bosses

bool gz_boss(std::string_view classname) { return who(classname) != Who::none; }
bool gz_boss(const Q2Monster& m) { return who(m) != Who::none; }

void gz_boss_spares(Q2Server& s) {
  const size_t mapped = s.entities.size();
  for (size_t i = 0; i < mapped; i++) {
    const Q2Entity& c = s.entities[i];
    const Who w = who(c.classname);
    if (c.gone || w == Who::none || kind_of(s, c.classname) < 0) continue;
    Q2Entity spare = c;
    spare.classname = brood_class(w);
    spare.targetname.clear();
    spare.target.clear();
    spare.spawnflags = 0;
    spare.block = -2 - static_cast<int>(i);
    for (int n = 0; n < kSpares; n++) s.entities.push_back(spare);  // `c` may move
  }
}

void gz_boss_spawned(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  const int sk = std::clamp(skill(s), 0, 3);
  const Who w = who(m);
  int health = 0;
  if (w == Who::carrier) {
    constexpr int kHealth[4] = {2000, 2000, 3000, 4000};
    health = kHealth[sk];
  } else {
    health = (w == Who::widow ? 2000 : 2800) + 1000 * sk;
    if (sk == 3) m.shield = w == Who::widow ? 500 : 750;
  }
  if (coop(s)) health += 500 * sk;
  e.health = e.max_health = health;
  m.boss = Q2Boss{};
}

bool gz_boss_think(Q2Server& s, Q2Monster& m) {
  Q2Boss& b = m.boss;
  const Who w = who(m);
  if (b.move == kNone) {
    if (m.enemy == -1 || !foe_alive(s, m.enemy)) return false;
    const bool attacks = w == Who::carrier ? carrier_attacks(s, m)
                         : w == Who::widow ? widow_attacks(s, m)
                                           : widow2_attacks(s, m);
    if (!attacks || b.move == kNone) return false;
  }
  const int mv = b.move, i = b.frame;
  const Frames f = kFrames[mv];
  const int frame =
      mv == kBlaster ? f.first + b.step : f.first + std::min<int>(i, std::max(0, f.count - 1));
  show(m, frame, f);
  m.busy_until = s.level_time + kStep;
  const bool goes_on = w == Who::carrier ? carrier_frame(s, m, mv, i)
                       : w == Who::widow ? widow_frame(s, m, mv, i)
                                         : widow2_frame(s, m, mv, i);
  if (goes_on && b.move == mv && b.frame == i) {
    b.frame++;
    if (b.frame >= f.count) begin(m, kNone);
  }
  return true;
}

void gz_boss_pain(Q2Server& s, Q2Monster& m, int damage) {
  switch (who(m)) {
    case Who::carrier:
      carrier_pain(s, m, damage);
      return;
    case Who::widow:
      widow_pain(s, m, damage, false);
      return;
    case Who::widow2:
      widow_pain(s, m, damage, true);
      return;
    case Who::none:
      return;
  }
}

void gz_boss_died(Q2Server& s, Q2Monster& m) {
  const Who w = who(m);
  for (int& i : m.boss.brood) {  // a spawn cut short: its grows go back
    if (i >= 0) s.monsters[size_t(i)].grow_until = 0;
    i = -1;
  }
  m.boss.move = kNone;
  m.boss.manual = false;
  m.boss.multiplier = 1;
  m.boss.invulnerable_until = 0;
  m.boss.dying = 0;
  if (w == Who::carrier) sound(s, m.entity, "carrier/death.wav", 0);
  if (w == Who::widow2) sound(s, m.entity, "widow/death.wav", 0);
  if (w != Who::widow2) return;
  for (Q2Monster& o : s.monsters) {  // every stalker in the level dies with her
    if (&o == &m || o.dead || o.waiting || kind(o).classname != std::string_view(kStalker))
      continue;
    const Q2Entity& oe = body(s, o);
    if (oe.gone || oe.health <= 0) continue;
    monster_damage(s, o.entity, -1, oe.health + 1, {});
  }
}

bool gz_boss_lie(Q2Server& s, Q2Monster& m) {
  switch (who(m)) {
    case Who::widow:
      widow_dies(s, m);
      return true;
    case Who::widow2:
      widow2_dies(s, m);
      return true;
    default:
      return false;  // the carrier burns down as the base game's bosses do
  }
}

bool gz_boss_untouchable(const Q2Server& s, const Q2Monster& m) {
  const Who w = who(m);
  if (w == Who::none) return false;
  if (!m.dead) return s.level_time < m.boss.invulnerable_until;
  if (w == Who::widow) return true;  // beaming out, then her legs
  return w == Who::widow2 && m.boss.dying < 57 + kDeadFrames;
}

void gz_boss_row(const Q2Server& s, const Q2Monster& m, ge::shooter::WorldEntity& r) {
  const Who w = who(m);
  if (w == Who::widow && m.boss.legs >= 0) {  // her legs
    const auto at = std::find(s.models.begin(), s.models.end(), kLegs);
    if (at != s.models.end()) r.modelindex = static_cast<int>(at - s.models.begin());
    r.frame = m.boss.legs;
    r.skin = 0;
    return;
  }
  if (w == Who::widow2 && m.dead && m.boss.dying >= 56)
    r.frame = dead_frame(std::min(m.boss.dying - 56, kDeadFrames - 1));
}

BossContent gz_boss_content(std::string_view classname) {
  BossContent c;
  switch (who(classname)) {
    case Who::carrier:
      c = {.kinds = {kFlyer, kKamikaze},
           .models = {kSpawnGrow, "models/items/spawngro/tris.md2"},
           .sounds = {"carrier/pain_sm.wav", "carrier/pain_md.wav", "carrier/pain_lg.wav",
                      "carrier/death.wav", kRailSound, kSpawnSound, "infantry/infatck1.wav",
                      "gunner/gunatck3.wav", "weapons/grenlb1b.wav", "tank/rocket.wav",
                      "weapons/rockfly.wav"}};
      break;
    case Who::widow:
      c = {.kinds = {kStalker},
           .models = {kSpawnGrow, kLegs, "models/monsters/blackwidow/gib1/tris.md2",
                      "models/monsters/blackwidow/gib2/tris.md2",
                      "models/monsters/blackwidow/gib3/tris.md2"},
           .sounds = {"widow/bw1pain1.wav", "widow/bw1pain2.wav", "widow/bw1pain3.wav",
                      "misc/bwidowbeamout.wav", "widow/bwstep2.wav", "widow/bwstep3.wav",
                      "widow/laugh.wav", kRailSound, kSpawnSound, "tank/tnkatck3.wav",
                      "misc/bigtele.wav"}};
      break;
    case Who::widow2:
      c = {.kinds = {kStalker},
           .models = {kSpawnGrow, "models/monsters/blackwidow/gib3/tris.md2",
                      "models/monsters/blackwidow2/gib1/tris.md2",
                      "models/monsters/blackwidow2/gib2/tris.md2",
                      "models/monsters/blackwidow2/gib3/tris.md2",
                      "models/monsters/blackwidow2/gib4/tris.md2"},
           .sounds = {"widow/bw2pain1.wav", "widow/bw2pain2.wav", "widow/bw2pain3.wav",
                      "widow/death.wav", "brain/brnatck3.wav", "weapons/disrupt.wav",
                      "weapons/disint2.wav", "misc/fhit3.wav", "tank/tnkatck3.wav",
                      "infantry/melee2.wav", "bosshovr/bhvunqv1.wav", kSpawnSound}};
      break;
    case Who::none:
      break;
  }
  return c;
}

}  // namespace shooters_edge::server::monster_ai
