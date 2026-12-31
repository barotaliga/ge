// The grapple at work: q2_grapple.hpp says what it does.
//
// ge:summary Quake II's grapple on our server: the hook's flight and bite, the pull, the hand
// ge:keywords q2-grapple grapple_fire grapple_missile grapple_pull grapple_hand hook grhang-wav
// ge:skill shooter
// ge:test tests/shooters_edge_q2_grapple_test.cpp
#include "shooters_edge/games/q2/server/q2_grapple.hpp"

#include <utility>

#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_fight;

namespace {

constexpr int kHand = int(SqWeapon::grapple);
constexpr double kStaysUp_s = 1e6;  // it flies until it meets something

enum Sample : uint8_t { kThrown, kBites, kDraws, kHangs, kComesBack, kSamples };
constexpr const char* kHeard[kSamples] = {gc::kQ2HookFiles.thrown, gc::kQ2HookFiles.bites,
                                          gc::kQ2HookFiles.draws, gc::kQ2HookFiles.hangs,
                                          gc::kQ2HookFiles.comes_back};

float loudness(const Q2Player& p) { return p.silencer_shots > 0 ? 0.2f : 1.0f; }

void heard_from(Q2Server& s, int slot, Sample sample) {
  sound(s, slot + 1, unpack(s.players[slot].move.origin), kHeard[sample],
        loudness(s.players[slot]));
}

// His hook in the world, null when he has none out.
Q2Missile* hook_of(Q2Server& s, int slot) {
  const Q2GrappleSeat& g = s.players[slot].grapple;
  if (g.hook == Q2Hook::none || g.missile < 0) return nullptr;
  Q2Missile& m = s.missiles[g.missile];
  return m.live && m.kind == SqShot::grapple && m.owner == slot ? &m : nullptr;
}

bool bites(const Q2GrappleSeat& g) { return gc::q2_hook_holds(g.hook); }

using Axes = gc::ShotAxes<sh::Vec3f>;
Axes axes_of(const Q2Player& p) {
  const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  return {ax.forward, ax.right, ax.up};
}

void bite(Q2Server& s, Q2Missile& m, const Line& at) {
  Q2GrappleSeat& g = s.players[m.owner].grapple;
  g.hook = Q2Hook::bitten;
  g.mover = at.mover;
  m.origin = at.end;
  m.velocity = {};
  m.resting = true;
  if (at.mover >= 0) g.in = m.origin - s.entities[size_t(at.mover)].origin;
  effect(s, "te_sparks", m.origin, at.normal);
  heard_from(s, m.owner, kDraws);
  sound(s, int(missile_row(s, m)), m.origin, kHeard[kBites], loudness(s.players[m.owner]));
}

// It met something at the end of `l`: flesh is struck, the sky swallows it, the rest it bites.
void meet(Q2Server& s, Q2Missile& m, const Line& l) {
  const int owner = m.owner;
  monster_noise(s, owner, l.end, true);
  bool struck = true;
  if (l.sky && l.player < 0 && l.mover < 0)
    ;
  else if (l.player >= 0)
    hurt(s, l.player, owner, m.velocity, m.damage, 1, false, kHand);
  else if (l.mover >= 0 && monster_index(s, l.mover) >= 0)
    monster_damage(s, l.mover, monster_hurt_by(owner, -1), m.damage, m.velocity, false, &l.end);
  else
    struck = l.mover >= 0 && map_damage(s, l.mover, owner, m.damage);
  if (struck)
    grapple_let_go(s, owner);
  else
    bite(s, m, l);
}

void show_cable(Q2Server& s, int slot, const Q2Missile& m) {
  const Q2Player& p = s.players[slot];
  const sh::Vec3f feet = unpack(p.move.origin);
  const sh::Vec3f hand =
      gc::q2_hook_cable_from(axes_of(p), float(gun_side(s, slot)), float(p.view_height));
  if (sh::length(m.origin - feet - hand) < gc::kQ2HookNear) return;
  line_effect(s, "te_grapple_cable", feet, m.origin, slot + 1);
  s.out.events.back().offset = hand;
}

}  // namespace

std::span<const char* const> grapple_sounds() { return kHeard; }

bool grapple_has(const Q2Server& s, int slot) { return bites(s.players[slot].grapple); }

bool grapple_breaks_fall(const Q2Server& s, int slot) {
  return grapple_has(s, slot) ||
         s.level_time <= s.players[slot].grapple.let_go_at + gc::kQ2HookSoft_s + 0.001;
}

void grapple_let_go(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  if (p.grapple.hook == Q2Hook::none) return;
  if (Q2Missile* m = hook_of(s, slot)) m->live = false;
  p.grapple = Q2GrappleSeat{.let_go_at = s.level_time};
  p.move.flags = static_cast<uint8_t>(p.move.flags & ~gc::kSqNoPrediction);
  heard_from(s, slot, kComesBack);
}

void grapple_fire(Q2Server& s, int slot) {
  grapple_let_go(s, slot);
  Q2Player& p = s.players[slot];
  Q2Missile* m = new_missile(s);
  if (m == nullptr) return;
  const SqWeaponRow& row = kSqWeapons[kHand];
  const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  const sh::Vec3f origin = unpack(p.move.origin);
  const sh::Vec3f start = origin + ax.forward * row.forward +
                          ax.right * (row.right * gun_side(s, slot)) +
                          sh::Vec3f{0, 0, p.view_height - 6};
  *m = Q2Missile{};
  m->live = true;
  m->kind = SqShot::grapple;
  m->owner = slot;
  m->weapon = kHand;
  m->origin = start;
  m->velocity = ax.forward * gc::kQ2HookSpeed;
  m->damage = row.damage_dm;
  m->dies_at = s.level_time + kStaysUp_s;
  p.grapple = Q2GrappleSeat{.hook = Q2Hook::flying, .missile = int(m - s.missiles)};
  p.pose.shot = true;
  p.hostile_until = s.level_time + 1;
  heard_from(s, slot, kThrown);
  if (p.silencer_shots <= 0) monster_noise(s, slot);
  // A wall between him and the gun's end: it is met from where he stands.
  const Line reach = shoot_line(s, origin, start, 1u << slot);
  if (reach.fraction < 1) meet(s, *m, reach);
}

bool grapple_missile(Q2Server& s, Q2Missile& m) {
  if (m.kind != SqShot::grapple) return false;
  if (m.owner < 0 || hook_of(s, m.owner) != &m) {
    m.live = false;  // nobody's any more
    return true;
  }
  const Q2GrappleSeat& g = s.players[m.owner].grapple;
  if (g.hook == Q2Hook::flying) {
    const sh::Vec3f to = m.origin + m.velocity * s.step;
    const Line l = shoot_line(s, m.origin, to, 1u << m.owner);
    if (l.fraction < 1 || l.player >= 0)
      meet(s, m, l);
    else
      m.origin = to;
  } else if (g.mover >= 0) {
    const Q2Entity& e = s.entities[size_t(g.mover)];
    if (e.gone || e.hidden)
      grapple_let_go(s, m.owner);
    else
      m.origin = e.origin + g.in;
  }
  if (m.live && s.tenth) show_cable(s, m.owner, m);
  return true;
}

bool grapple_hand(Q2Server& s, int slot, bool attack) {
  Q2Player& p = s.players[slot];
  SqHand& h = p.hand;
  if (h.weapon != kHand || p.grapple.hook == Q2Hook::none) return false;
  const SqWeaponRow& row = kSqWeapons[kHand];
  const bool firing = h.state == SqHandState::firing;
  if (!attack) {
    grapple_let_go(s, slot);
    return sq_hook_hand(h, attack);
  }
  if (bites(p.grapple)) {
    if (firing && h.pending >= 0 && h.pending != kHand) {  // his hands are free for another
      h.state = SqHandState::dropping;
      h.frame = row.last_idle + 1;
      return true;
    }
    if (h.state == SqHandState::ready && h.pending < 0) {  // taken up again: it still holds
      h.state = SqHandState::firing;
      h.frame = row.last_fire;
      return true;
    }
  }
  return sq_hook_hand(h, attack);
}

void grapple_pull(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  if (!bites(p.grapple)) return;
  const Q2Missile* m = hook_of(s, slot);
  if (m == nullptr) return grapple_let_go(s, slot);
  sh::Vec3f way = m->origin - unpack(p.move.origin) - sh::Vec3f{0, 0, p.view_height};
  const float off = sh::normalize(way);
  const Q2Hook was = std::exchange(p.grapple.hook, gc::q2_hook_drawn(p.grapple.hook, off));
  if (was != p.grapple.hook) {
    p.move.flags |= gc::kSqNoPrediction;  // he sways where he hangs: no client guesses it
    heard_from(s, slot, kHangs);
  }
  const float gravity = static_cast<float>(s.cvars.find("sv_gravity")->number) * p.gravity;
  pack(p.move.velocity, gc::q2_hook_pull(way, gravity));
}

bool grapple_command(Q2Server& s, int slot, std::string_view word) {
  if (word != "hook" && word != "unhook") return false;
  Q2Player& p = s.players[slot];
  const ge::console::Cvar* asked = s.cvars.find("sv_grapple");
  if (!s.hooks || asked->value.empty()) {
    if (word == "hook") fight_print(s, slot, "There is no grapple in this match.\n", 2);
    return true;
  }
  if (word == "unhook") {
    if (p.grapple.on_key) grapple_let_go(s, slot);
  } else if (fightable(s, slot) && p.hand.weapon != kHand) {
    grapple_fire(s, slot);
    p.grapple.on_key = p.grapple.hook != Q2Hook::none;
  }
  return true;
}

}  // namespace shooters_edge::server
