// WHAT A CLIENT IS SENT: the entities one client's snapshot lists, picked by the eyes it looks
// from, the flag word each entity carries and the map's sight. Every game of this generation's
// server picks by it; a game hands in its flag bits and rules (`PickRules`), how one entity reads
// (`PickEnt`) and the sight (`Look`).
//
// - **The eyes.** The first is the game's (its player's eye, moved as the game moves it). Every
//   portal entity listed adds its far point as another eye, walked in turn, and portals met there
//   are followed too. Each eye clears its areas in the areas' mask (`Look::show`), so they add up.
// - **The walk**, entity by entity in number order, for each eye. Skipped: an entity not linked,
//   one already listed (the client's own entity counts as listed from the start and is never
//   sent), one sent to nobody, one sent to one other client, one sent to all but this client, and
//   one whose client mask lacks this client (a game with a mask: client numbers below 32 only).
// - **Camera mode** (`PickEye::camera`): from the first eye only portals count, listed and looked
//   through without a look: everything else comes from the far points.
// - **Sent to everyone**: listed without a look, never looked through.
// - **Seen** (`Look::sees`): listed, and a portal is looked through: at once in a game with no
//   portal range, else only when its origin is within its range of this eye (0: no range).
// - **Stand-ins**, seen, are never listed themselves: the single kind lists its master (when
// linked);
//   the many kind lists every linked entity not sent to nobody that names it as master.
// - **Sent unseen** (a game that asks, `PickRules::unseen`): an entity not seen, or a stand-in, is
//   still listed when the game says it must be (`PickEnt::unseen`), and named in `Picked::unseen`
//   so the game marks it not to be drawn.
// - **The list** is sorted by number; past the cap the rest is counted and dropped.
//
// ge:summary What a client is sent: the entities picked by its eyes, portals, the flag word and
// ge:summary the map's sight; stand-ins, camera mode, unseen sends, the cap
// ge:keywords snapshot-entities pick visibility portal camera stand-in master broadcast
// ge:keywords single-client not-single-client client-mask no-client sent-unseen no-draw cap eyes
// ge:keywords sight_pick pick_rules pick_ent sight_look
// ge:skill gen3 net
// ge:test tests/gen3_pick_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include "gen3/sight.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

// The game's flag bits for each meaning (0: the game has no such flag).
struct PickFlags {
  int32_t to_nobody = 0;
  int32_t to_one = 0;          // only to the client the entity's single-client number names
  int32_t to_all_but_one = 0;  // to every client but that one
  int32_t client_mask = 0;     // to the clients whose bits the single-client number sets
  int32_t to_everyone = 0;
  int32_t portal = 0;         // its far point (`PickEnt::far`) is another eye
  int32_t stand_in = 0;       // seen, it lists its master instead of itself
  int32_t stand_in_many = 0;  // seen, it lists every entity naming it as master
};

struct PickRules {
  PickFlags flags;
  bool portal_range = false;  // a portal is looked through only within its range of the eye
  bool unseen = false;        // entities the game names are sent though not seen
  int cap = 0;                // the most entities a snapshot lists
};

// What the walk reads of one entity.
struct PickEnt {
  bool linked = false;
  bool unseen = false;  // the game would send it unseen (its own reason: an event now, a body)
  int32_t flags = 0;
  int32_t single_client = 0;
  int32_t master = -1;       // a stand-in's master, or the stand-in a master names
  int32_t portal_range = 0;  // 0: none
  ge::shooter::Vec3f origin{}, far{};
};

struct PickEye {
  ge::shooter::Vec3f at{};
  int32_t self = -1;  // the client's own entity
  bool camera = false;
};

// One snapshot's pick. Kept between calls so it allocates only as it grows.
struct Picked {
  std::vector<int32_t> numbers;  // sorted
  std::vector<int32_t> unseen;   // of `numbers`, those sent though not seen
  int eyes = 0;
  int area_bytes = 0;
  int kept_back = 0;  // past the cap
  std::vector<uint8_t> listed;
  std::vector<ge::shooter::Vec3f> far;
};

// The map's sight as a pick looks: `Reach` answers an entity's `const SightReach&`.
template <class Reach>
struct SightLook {
  const Sight& sight;
  Reach reach;
  SightEye eye(ge::shooter::Vec3f at) const { return sight_eye(sight, at); }
  bool sees(const SightEye& e, int32_t n) const { return sight_sees(sight, e, reach(n)); }
  int show(const SightEye& e, std::span<uint8_t> mask) const { return sight_show(sight, e, mask); }
};
template <class Reach>
SightLook(const Sight&, Reach) -> SightLook<Reach>;

namespace pick_detail {

inline bool barred(const PickFlags& f, const PickEnt& e, int32_t self) {
  if (e.flags & f.to_nobody) return true;
  if ((e.flags & f.to_one) && e.single_client != self) return true;
  if ((e.flags & f.to_all_but_one) && e.single_client == self) return true;
  if (e.flags & f.client_mask)
    return self < 0 || self >= 32 || (uint32_t(e.single_client) & (1u << uint32_t(self))) == 0;
  return false;
}

inline bool within(const PickEnt& e, ge::shooter::Vec3f from) {
  if (e.portal_range == 0) return true;
  const float dx = e.origin.x - from.x, dy = e.origin.y - from.y, dz = e.origin.z - from.z;
  const float range = float(e.portal_range);
  return dx * dx + dy * dy + dz * dz <= range * range;
}

}  // namespace pick_detail

// Picks for one client among entities 0..count-1. `read(n)` answers a `PickEnt`; `look` has
// `eye(at)`, `sees(eye, n)` and `show(eye, mask)` (`SightLook` over the map's sight).
template <class Read, class Look>
void sight_pick(const PickRules& rules, const PickEye& first, int32_t count, const Read& read,
                const Look& look, std::span<uint8_t> areas, Picked& out) {
  const PickFlags& f = rules.flags;
  out.numbers.clear();
  out.unseen.clear();
  out.eyes = 0;
  out.area_bytes = 0;
  out.kept_back = 0;
  out.listed.assign(size_t(std::max(count, 0)), uint8_t(0));
  out.far.clear();
  std::fill(areas.begin(), areas.end(), uint8_t(0xff));
  if (first.self >= 0 && first.self < count) out.listed[size_t(first.self)] = 1;
  const auto list = [&](int32_t n) {
    out.listed[size_t(n)] = 1;
    out.numbers.push_back(n);
  };
  out.far.push_back(first.at);
  for (size_t at = 0; at < out.far.size(); at++) {
    const ge::shooter::Vec3f from = out.far[at];
    const bool camera = first.camera && at == 0;
    const auto eye = look.eye(from);
    out.area_bytes = look.show(eye, areas);
    out.eyes++;
    for (int32_t n = 0; n < count; n++) {
      if (out.listed[size_t(n)]) continue;
      const PickEnt e = read(n);
      if (!e.linked || pick_detail::barred(f, e, first.self)) continue;
      if (camera) {
        if (!(e.flags & f.portal)) continue;
        list(n);
        out.far.push_back(e.far);
        continue;
      }
      if (e.flags & f.to_everyone) {
        list(n);
        continue;
      }
      bool shown = look.sees(eye, n);
      if (shown && (e.flags & f.stand_in)) {
        const int32_t m = e.master;
        if (m >= 0 && m < count && !out.listed[size_t(m)] && read(m).linked) list(m);
        shown = false;
      } else if (shown && (e.flags & f.stand_in_many)) {
        for (int32_t m = 0; m < count; m++) {
          if (m == n || out.listed[size_t(m)]) continue;
          const PickEnt o = read(m);
          if (o.linked && !(o.flags & f.to_nobody) && o.master == n) list(m);
        }
        shown = false;
      }
      if (shown) {
        list(n);
        if ((e.flags & f.portal) && (!rules.portal_range || pick_detail::within(e, from)))
          out.far.push_back(e.far);
        continue;
      }
      if (rules.unseen && e.unseen) {
        list(n);
        out.unseen.push_back(n);
      }
    }
  }
  std::sort(out.numbers.begin(), out.numbers.end());
  std::sort(out.unseen.begin(), out.unseen.end());
  if (rules.cap > 0 && int(out.numbers.size()) > rules.cap) {
    out.kept_back = int(out.numbers.size()) - rules.cap;
    out.numbers.resize(size_t(rules.cap));
  }
}

}  // namespace ge::gen3
