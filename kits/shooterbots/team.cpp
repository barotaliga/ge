// A team of fighters (team.hpp): the roster's bits, a member's message, the lab's counts.
//
// ge:summary A team of fighters: the roster, a member's message said, the role counts
// ge:keywords team_init team_say team_count roster friends key-areas
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "shooterbots/team.hpp"

#include <string>

namespace ge::shooterbots {

bool team_say(Fighter& f, double t, const std::string& text, const sh::Vec3f* at) {
  if (!f.team || !f.features[ge::shooterbots::Feature::talk] || t - f.said_at < f.team->say_gap_s)
    return false;
  for (const HeardLine& h : f.mind.heard)
    if (h.text == text && t - h.t < kRepeat_s) return false;  // a mate just said it
  Team& tm = *f.team;
  f.said_at = t;
  tm.stats.messages++;
  tm.log.push_back({t, f.slot, text});
  f.outbox.push_back(text);
  if (f.voiced) f.voice_out.push_back({text, at ? *at : sh::Vec3f{}, at != nullptr});
  return true;
}

void team_init(Team& t) {
  t.friends = 0;
  for (const Fighter* f : t.members)
    if (f->slot >= 0 && f->slot < 32) t.friends |= 1u << f->slot;
  t.hold_item = t.quad_item = -1;
  if (t.members.empty()) return;
  const std::vector<ItemSpot>& items = t.members[0]->items;
  int best = -1;
  for (size_t i = 0; i < items.size(); i++) {
    const ItemKind k = items[i].kind;
    const int rank = k == ItemKind::armor3   ? 3
                     : k == ItemKind::armor2 ? 2
                     : k == ItemKind::armor1 ? 1
                                             : 0;
    if (rank > best && rank > 0 && items[i].node >= 0) {
      best = rank;
      t.hold_item = static_cast<int32_t>(i);
    }
    if (k == ItemKind::quad && items[i].node >= 0 && t.quad_item < 0)
      t.quad_item = static_cast<int32_t>(i);
  }
}

void team_count(Team& t) {
  for (Fighter* f : t.members) t.stats.role_commands[static_cast<int>(f->role)]++;
}

const char* role_name(Role r) {
  switch (r) {
    case Role::free:
      return "free";
    case Role::hold:
      return "hold";
    case Role::rush:
      return "rush";
    case Role::carry:
      return "carry";
    case Role::push:
      return "push";
  }
  return "?";
}

const char* fight_mode_name(FightMode m) {
  switch (m) {
    case FightMode::roam:
      return "roam";
    case FightMode::fight:
      return "fight";
    case FightMode::chase:
      return "chase";
    case FightMode::retreat:
      return "retreat";
  }
  return "?";
}

}  // namespace ge::shooterbots
