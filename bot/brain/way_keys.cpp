// The way through's keys (way_keys.hpp).
//
// ge:summary Quake's keys: where one lies now; keycard hatches shut until the key is held
// ge:keywords way_key_hatches way_keys_follow trigger_usekey func_rotate_door func_movewall
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_keys_test.cpp
#include "bot/brain/way_keys.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "bot/brain/way_charge.hpp"
#include "bot/brain/way_gates.hpp"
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

int way_key_come(const BotView& s, sh::Vec3f from) {
  constexpr float kBeside = 48, kFall = 256;  // it is thrown out, and drops to the floor
  // Among all that is drawn: Quake II's dropped things lie past the server's own entities. Told by
  // its model: the view says of an item's solidity nothing.
  for (size_t e = static_cast<size_t>(s.sv.set.maxclients) + 1; e < s.world.entities.size(); e++) {
    const sh::WorldEntity& d = s.world.entities[e];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size() ||
        s.models[static_cast<size_t>(d.modelindex)].find("items/keys/") == std::string::npos)
      continue;
    const sh::Vec3f off = d.origin - from;
    if (std::fabs(off.x) < kBeside && std::fabs(off.y) < kBeside && off.z < kBeside &&
        off.z > -kFall)
      return static_cast<int>(e);
  }
  return -1;
}

void way_keys_follow(WayThrough& w, const NavGraph& g, const BotView& s) {
  constexpr float kMoved = 32, kTall = 32, kWide = 16, kUnder = 24;
  for (WayStep& st : w.steps) {
    if (way_is_charge(st)) {
      if (st.done || st.ent >= 0) continue;
      st.ent = way_charge_come(st, s);
      if (st.ent < 0) continue;
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(st.ent)];
      st.lo = d.absmin;
      st.hi = d.absmax;
      st.node = way_node_in(g, st.lo, st.hi, true);
      continue;
    }
    if (st.comes && !st.done) {
      if (st.ent < 0) st.ent = way_key_come(s, st.lo);
      if (st.ent < 0) continue;
      const sh::WorldEntity& key = s.world.entities[static_cast<size_t>(st.ent)];
      const sh::Vec3f half{kWide, kWide, kWide};
      if (key.free || way_parts::dist(key.origin - half, st.lo) < 1) continue;  // it lies still
      st.lo = key.origin - half;
      st.hi = key.origin + sh::Vec3f{kWide, kWide, kTall};
      st.node = way_node_in(g, st.lo, st.hi, true);
      continue;
    }
    // (city2's data spinner rides a stand up out of its pit: its place down there is no way.)
    const int lies = st.lies >= 0 ? st.lies : st.ent;
    if (st.kind != WayKind::key || st.done || lies < 0) continue;
    const sh::Edict& key = s.sv.edicts[static_cast<size_t>(lies)];
    if (key.free || key.modelindex <= 0) continue;  // out of his sight, or taken
    const sh::Vec3f was{(st.lo.x + st.hi.x) / 2, (st.lo.y + st.hi.y) / 2, st.lo.z};
    if (way_parts::dist(key.origin, was) < kMoved) continue;
    st.lo = {key.origin.x - kWide, key.origin.y - kWide, key.origin.z};
    st.hi = {key.origin.x + kWide, key.origin.y + kWide, key.origin.z + kTall};
    st.node = way_node_in(g, {st.lo.x, st.lo.y, st.lo.z - kUnder}, st.hi, true);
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

std::string way_lock_item(const std::vector<EntityBlock>& blocks, const char* name) {
  if (name == nullptr) return {};
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* bn = block_value(b, "targetname");
    if (!cn || !bn || std::strcmp(cn, "trigger_key") != 0 || std::strcmp(bn, name) != 0) continue;
    const char* item = block_value(b, "item");
    return item != nullptr ? item : cn;
  }
  return {};
}

bool way_key_waits(const WayThrough& w, const std::string& lock) {
  if (w.keys_carried && lock == "key_power_cube") return false;  // the one key held by the handful
  bool here = false;
  for (const WayStep& st : w.steps) {
    if (st.kind != WayKind::key || st.name != lock) continue;
    if (st.done) return false;
    here = true;
  }
  return here;
}

bool way_key_in_hand(const WayThrough& w, const std::string& lock) {
  return std::ranges::any_of(w.steps, [&](const WayStep& st) {
    return st.kind == WayKind::key && st.done && st.name == lock;
  });
}

bool way_bears(const WayThrough& w, int e) {
  return std::find(w.key_monsters.begin(), w.key_monsters.end(), e) != w.key_monsters.end();
}

void way_key_bearers(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks) {
  constexpr float kSpawnNear = 64;  // one this near its block's spot is that block's, units
  for (const EntityBlock& by : blocks) {
    const char* cn = block_value(by, "classname");
    const char* org = block_value(by, "origin");
    const char* fires = block_value(by, "deathtarget");
    if (fires == nullptr) fires = block_value(by, "target");
    if (!cn || !org || !fires) continue;
    if (std::strncmp(cn, "monster_", 8) != 0 && std::strcmp(cn, "misc_insane") != 0) continue;
    for (const EntityBlock& sp : blocks) {
      const char* sc = block_value(sp, "classname");
      const char* sn = block_value(sp, "targetname");
      const char* what = block_value(sp, "target");
      const char* at = block_value(sp, "origin");
      if (!sc || !sn || !what || !at || std::strcmp(sc, "target_spawner") != 0 ||
          std::strcmp(sn, fires) != 0 || std::strncmp(what, "key_", 4) != 0)
        continue;
      const int bearer = way_monster_near(s, way_parts::origin_of(org), kSpawnNear);
      if (bearer < 0) continue;  // dead on a visit before, and the key taken
      w.key_monsters.push_back(bearer);
      WayStep st;
      st.kind = WayKind::key;
      st.opens = true;
      st.comes = true;
      st.lo = st.hi = way_parts::origin_of(at);
      st.name = what;
      w.steps.push_back(st);
    }
  }
}

}  // namespace ge::shooterbots
