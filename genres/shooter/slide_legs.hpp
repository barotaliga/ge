// A SLIDE AS LEGS AND A TURNING RULE. Every game's slide carries the box the same way: a leg is
// one sweep along the velocity for what is left of the step; the box goes as far as the sweep
// got, the solid met is touched, its plane noted, the time used taken off, and the velocity
// turned before the next leg. What differs from game to game is small and is the RULE a set
// brings (a struct, so the legs call it with no indirection):
//
//   kLegs              how many legs a slide may take
//   traps(hit)         the sweep says the box is in a solid
//   trapped(body)      what a trapped box keeps of its velocity, and what it counts as having met
//   moved()            the box made distance (a rule may forget the planes it holds)
//   turn(body, normal) the velocity turned for the plane just met: `on` for the next leg, `halt`
//                      to end the slide here, `dead` to end it without the rule's last word
//   finish(body)       the rule's last word on the velocity (a timed state, the falling end)
//
// `HeldPlanes` is what a rule remembers of the planes met, and `turn_to_first_freeing` the turn
// Quake and Quake II share: the velocity taken along each plane held in turn until one leaves it
// out of all the others.
//
// ge:summary A slide as shared legs and a game's turning rule: held planes, the first-freeing turn
// ge:keywords slide legs turning-rule held-planes clip-planes crease first-freeing clip_velocity
// ge:keywords note-plane blocked floor collision-set slide_legs
// ge:skill shooter move
// ge:test tests/shooter_slide_test.cpp
#pragma once

#include "shooter/collision.hpp"

namespace ge::shooter {

// v - n (v . n) f, each component strictly within 0.1 of zero set to zero (compared in double).
Vec3f clip_velocity(Vec3f v, Vec3f normal, float overbounce);

// The planes a slide holds: the ones its velocity may not turn into.
struct HeldPlanes {
  static constexpr int kMost = 5;
  Vec3f at[kMost];
  int count = 0;

  bool full() const { return count >= kMost; }
  void hold(Vec3f normal) { at[count++] = normal; }
  void forget() { count = 0; }
  // One held already faces the way `normal` does.
  bool faces(Vec3f normal) const {
    for (int i = 0; i < count; ++i)
      if (dot(normal, at[i]) > 0.99f) return true;
    return false;
  }
  // `v` points into none of them, plane `but` aside.
  bool frees(Vec3f v, int but) const {
    for (int i = 0; i < count; ++i)
      if (i != but && dot(v, at[i]) < 0) return false;
    return true;
  }
};

enum class Turn : uint8_t { on, halt, dead };

// The plane a leg met, in the body's answer: its kind, and the floor it may be.
inline void note_plane(CollideBody& b, const CollideTrace& hit) {
  const int kind = collide_plane_kind(hit.normal);
  b.blocked |= kind;
  if (kind != kCollideFloor) return;
  b.floor_entity = hit.entity;
  b.floor_normal = hit.normal;
}

// The slide: legs until one arrives, the rule ends it or its legs are spent. `b.blocked` gathers
// what was met (0 after it: the box got where it was going).
template <class Rule>
void slide_legs(CollideBody& b, Rule& rule) {
  float left = b.seconds;
  for (int leg = 0; leg < Rule::kLegs; ++leg) {
    const CollideTrace hit = b.sweep(b.origin, mad(b.origin, left, b.velocity));
    if (rule.traps(hit)) {
      rule.trapped(b);
      return;
    }
    if (hit.fraction > 0) {
      b.origin = hit.end;
      rule.moved();
    }
    if (hit.fraction == 1) break;
    b.met(hit.entity);
    note_plane(b, hit);
    left -= left * hit.fraction;
    const Turn turned = rule.turn(b, hit.normal);
    if (turned == Turn::dead) return;
    if (turned == Turn::halt) break;
  }
  rule.finish(b);
}

// The turn Quake and Quake II share. Each plane held, in the order met, turns a velocity along
// itself (`bounce` times its part into the plane taken out): the one the slide `set_out` with, or
// under `running` the velocity as the planes before left it. The first turn that points into no
// other plane held is the new velocity. When none does, two planes leave their crease to run
// along and any other number stops the box. A velocity turned against the one the slide set out
// with stops it too, so a box in a corner does not shake.
inline Turn turn_to_first_freeing(CollideBody& b, const HeldPlanes& held, Vec3f set_out,
                                  float bounce, bool running) {
  Vec3f v = b.velocity;
  bool freed = false;
  for (int i = 0; i < held.count && !freed; ++i) {
    v = clip_velocity(running ? v : set_out, held.at[i], bounce);
    freed = held.frees(v, i);
  }
  if (!freed) {
    if (held.count != 2) {
      b.velocity = {};
      return Turn::halt;
    }
    const Vec3f crease = cross(held.at[0], held.at[1]);
    v = crease * dot(crease, v);
  }
  b.velocity = v;
  if (dot(v, set_out) <= 0) {
    b.velocity = {};
    return Turn::halt;
  }
  return Turn::on;
}

}  // namespace ge::shooter
