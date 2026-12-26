// A charge set down by what he pressed: rules in way_charge.hpp.
//
// ge:summary Finds the charges a button brings, and the steps that go to them
// ge:keywords way_charge charge barrel crane func_explosive appears blows-open door campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_charge_test.cpp
#include "bot/brain/way_charge.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

namespace {

constexpr int kAppears = 1;  // a breakable's spawnflag: not there until fired

int number(const EntityBlock& b, const char* key) {
  const char* v = block_value(b, key);
  return v != nullptr ? std::atoi(v) : 0;
}

bool is_breakable(const EntityBlock& b) {
  const char* cn = block_value(b, "classname");
  const char* model = block_value(b, "model");
  return cn != nullptr && model != nullptr && model[0] == '*' &&
         std::strcmp(cn, "func_explosive") == 0;
}

// Whether `name` is a wall's that only a blast takes away.
bool names_wall(const std::vector<EntityBlock>& blocks, const char* name) {
  return std::any_of(blocks.begin(), blocks.end(), [&](const EntityBlock& b) {
    const char* tn = block_value(b, "targetname");
    return is_breakable(b) && tn != nullptr && std::strcmp(tn, name) == 0 &&
           (number(b, "spawnflags") & kAppears) == 0 && number(b, "health") <= 0;
  });
}

}  // namespace

std::vector<WayCharge> way_charges(const std::vector<EntityBlock>& blocks) {
  std::vector<WayCharge> out;
  for (const EntityBlock& b : blocks) {
    const char* named = block_value(b, "targetname");
    const char* fires = block_value(b, "target");
    if (!is_breakable(b) || named == nullptr || fires == nullptr ||
        (number(b, "spawnflags") & kAppears) == 0 || number(b, "health") <= 0 ||
        !names_wall(blocks, fires))
      continue;
    out.push_back({block_value(b, "model"), named, fires});
  }
  return out;
}

std::vector<std::string> way_charge_names(const std::vector<EntityBlock>& blocks,
                                          const char* target) {
  std::vector<std::string> out;
  if (target == nullptr || target[0] == '\0') return out;
  const std::vector<WayCharge> charges = way_charges(blocks);
  if (charges.empty()) return out;
  std::vector<std::string> names{target};
  for (size_t k = 0; k < names.size(); k++) {
    for (const WayCharge& c : charges)
      if (c.named == names[k]) out.push_back(c.fires);
    for (const EntityBlock& b : blocks) {
      const char* cn = block_value(b, "classname");
      const char* tn = block_value(b, "targetname");
      const char* next = block_value(b, "target");
      if (cn == nullptr || tn == nullptr || next == nullptr || names[k] != tn ||
          std::strcmp(cn, "trigger_relay") != 0 ||
          std::find(names.begin(), names.end(), next) != names.end())
        continue;
      names.emplace_back(next);
    }
  }
  return out;
}

void way_charge_steps(WayThrough& w, const std::vector<EntityBlock>& blocks) {
  for (const WayCharge& c : way_charges(blocks)) {
    WayStep st;
    st.kind = WayKind::key;
    st.opens = true;
    st.comes = true;
    st.name = c.model;
    w.steps.push_back(st);
  }
}

bool way_is_charge(const WayStep& st) { return st.comes && !st.name.empty() && st.name[0] == '*'; }

int way_charge_come(const WayStep& st, const BotView& s) {
  return way_parts::edict_of(s, st.name.c_str());
}

}  // namespace ge::shooterbots
