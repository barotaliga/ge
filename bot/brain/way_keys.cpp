// The way through's keys (way_keys.hpp).
//
// ge:summary Quake's keys: where one lies now; keycard hatches shut until the key is held
// ge:keywords way_key_hatches way_keys_follow trigger_usekey func_rotate_door func_movewall
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/way_keys.hpp"

#include <cstdlib>
#include <cstring>

#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots {

bool way_quake_keys(const std::vector<EntityBlock>& blocks) {
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    if (cn && std::strncmp(cn, "item_key", 8) == 0) return true;
  }
  return false;
}

int way_key_lying(const BotView& s, sh::Vec3f at) {
  constexpr float kNear = 64;  // items fall to the floor under where the map puts them
  int found = -1;
  float best = kNear;
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || d.solid == sh::kSolidBsp) continue;
    const float away = way_parts::dist(d.origin, at);
    if (away >= best) continue;
    best = away;
    found = e;
  }
  return found;
}

void way_keys_follow(WayThrough& w, const NavGraph& g, const BotView& s) {
  constexpr float kMoved = 32, kTall = 32, kWide = 16, kUnder = 24;
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::key || st.done || st.lies < 0) continue;
    const sh::Edict& key = s.sv.edicts[static_cast<size_t>(st.lies)];
    if (key.free || key.modelindex <= 0) continue;  // out of his sight, or taken
    const sh::Vec3f was{(st.lo.x + st.hi.x) / 2, (st.lo.y + st.hi.y) / 2, st.lo.z};
    if (way_parts::dist(key.origin, was) < kMoved) continue;
    st.lo = {key.origin.x - kWide, key.origin.y - kWide, key.origin.z};
    st.hi = {key.origin.x + kWide, key.origin.y + kWide, key.origin.z + kTall};
    st.node = way_node_in(g, {st.lo.x, st.lo.y, st.lo.z - kUnder}, st.hi);
  }
}

void way_key_hatches(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks,
                     std::vector<int>& gates) {
  if (!way_quake_keys(blocks)) return;
  for (const EntityBlock& lock : blocks) {
    const char* cn = block_value(lock, "classname");
    const char* target = block_value(lock, "target");
    const char* model = block_value(lock, "model");
    if (!cn || !target || !model || model[0] != '*' || std::strcmp(cn, "trigger_usekey") != 0)
      continue;
    const char* sfv = block_value(lock, "spawnflags");
    const char* msg = block_value(lock, "message");
    const int sf = sfv ? std::atoi(sfv) : 0;
    const int key = (sf & 16) != 0                                 ? kKeySilver
                    : (sf & 8) != 0                                ? kKeyGold
                    : msg && std::strstr(msg, "silver") != nullptr ? kKeySilver
                    : msg && std::strstr(msg, "gold") != nullptr   ? kKeyGold
                                                                   : -1;
    if (key < 0) continue;
    for (const EntityBlock& door : blocks) {
      const char* dc = block_value(door, "classname");
      const char* dn = block_value(door, "targetname");
      const char* dt = block_value(door, "target");
      if (!dc || !dn || !dt || std::strcmp(dc, "func_rotate_door") != 0 ||
          std::strcmp(dn, target) != 0)
        continue;
      for (const EntityBlock& wall : blocks) {
        const char* wc = block_value(wall, "classname");
        const char* wn = block_value(wall, "targetname");
        const char* wm = block_value(wall, "model");
        if (!wc || !wn || !wm || std::strcmp(wc, "func_movewall") != 0 || std::strcmp(wn, dt) != 0)
          continue;
        const int e = way_parts::edict_of(s, wm);
        if (e < 0) continue;
        w.locked.push_back(e);
        w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
        w.locked_turns.push_back(0);
        w.key_doors.push_back({e, key});
        gates.push_back(e);
      }
    }
  }
}

}  // namespace ge::shooterbots
