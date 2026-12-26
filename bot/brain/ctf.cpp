// Capture the flag for every game (ctf.hpp): each member's part, where it sends him, the goal.
//
// ge:summary Capture the flag for every game: the split of parts, each part's place, the goal
// ge:keywords ctf capture-the-flag flag-carrier escort defend attack recover ctf_goal ctf_role
// ge:skill bots shooterbots
// ge:test tests/bot_ctf_test.cpp
#include "bot/brain/ctf.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "ai/why.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/foe_ledger.hpp"
#include "bot/brain/team.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

namespace {

constexpr float kCtfArmed = 1.15f;  // arms above a starting gun's (shotgun 1.1, blaster 1)
constexpr float kCtfPull = 1500;    // a dropped flag pulls every member this near

float apart(sh::Vec3f a, sh::Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

// The members other than the excluded, nearest `to` first (an unseen member last), ties by slot.
std::vector<size_t> nearest(const std::vector<CtfMember>& team, sh::Vec3f to,
                            const std::vector<bool>& out) {
  std::vector<size_t> order;
  for (size_t i = 0; i < team.size(); i++)
    if (!out[i]) order.push_back(i);
  const auto far = [&](size_t i) { return team[i].known ? apart(team[i].at, to) : 1e30f; };
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
    const float fa = far(a), fb = far(b);
    return fa != fb ? fa < fb : team[a].entity < team[b].entity;
  });
  return order;
}

// Where the carrier of flag `fl` is now: his own place when seen, else the flag's last.
sh::Vec3f carrier_at(const CtfFlag& fl, const std::vector<CtfMember>& team) {
  for (const CtfMember& m : team)
    if (m.entity == fl.carrier && m.known) return m.at;
  return fl.at;
}

}  // namespace

const char* ctf_role_name(CtfRole r) {
  static constexpr const char* kNames[kCtfRoles] = {"none",   "carry",  "escort",
                                                    "defend", "attack", "recover"};
  return kNames[static_cast<int>(r)];
}

CtfRole ctf_role(const CtfView& v, const std::vector<CtfMember>& team, size_t me) {
  if (!v.on || me >= team.size()) return CtfRole::none;
  const int32_t my = team[me].entity;
  if (v.theirs.state == CtfFlagState::carried && v.theirs.carrier == my) return CtfRole::carry;
  std::vector<bool> out(team.size(), false);
  for (size_t i = 0; i < team.size(); i++)  // a mate carrying their flag has his own part
    out[i] = v.theirs.state == CtfFlagState::carried && team[i].entity == v.theirs.carrier;
  const auto take = [&](sh::Vec3f to, size_t count) {
    const std::vector<size_t> order = nearest(team, to, out);
    bool mine = false;
    for (size_t k = 0; k < order.size() && k < count; k++) {
      out[order[k]] = true;
      mine |= order[k] == me;
    }
    return mine;
  };
  const size_t left = static_cast<size_t>(std::count(out.begin(), out.end(), false));
  // A dropped flag pulls every member near it (kCtfPull), whichever side's: its own got back
  // before the enemy's escort reaches it, theirs taken again before it is touched home.
  const auto pulled = [&](sh::Vec3f to) {
    bool mine = false;
    for (size_t i = 0; i < team.size(); i++) {
      if (out[i] || !team[i].known || apart(team[i].at, to) > kCtfPull) continue;
      out[i] = true;
      mine |= i == me;
    }
    return mine;
  };
  // Its own flag away from home: got back first.
  if (v.ours.state == CtfFlagState::dropped) {
    const size_t free_before = static_cast<size_t>(std::count(out.begin(), out.end(), false));
    if (pulled(v.ours.at)) return CtfRole::recover;
    // Nobody near it: the nearest goes.
    const size_t free_after = static_cast<size_t>(std::count(out.begin(), out.end(), false));
    if (free_after == free_before && take(v.ours.at, 1)) return CtfRole::recover;
  }
  if (v.ours.state == CtfFlagState::carried &&
      take(carrier_at(v.ours, team), left >= 4 ? size_t{2} : size_t{1}))
    return CtfRole::recover;
  if (v.theirs.state == CtfFlagState::dropped && pulled(v.theirs.at)) return CtfRole::attack;
  // The base kept by half the team while its flag is home, a quarter while it is away (nothing
  // there to keep but the stand it comes back to), in a team big enough to spare one: the nearest
  // when every member left is seen, else the lowest numbers, so members that see different mates
  // still agree on the keepers.
  if (left >= 3) {
    const size_t keepers = v.ours.state == CtfFlagState::home ? left / 2 : left / 4;
    bool all_known = true;
    std::vector<size_t> free;
    for (size_t i = 0; i < team.size(); i++) {
      if (out[i]) continue;
      all_known &= team[i].known;
      free.push_back(i);
    }
    std::stable_sort(free.begin(), free.end(),
                     [&](size_t a, size_t b) { return team[a].entity < team[b].entity; });
    const auto lowest = [&] {
      for (size_t k = 0; k < free.size() && k < keepers; k++)
        if (free[k] == me) return true;
      return false;
    };
    if (keepers > 0 && (all_known ? take(v.ours.base, keepers) : lowest())) return CtfRole::defend;
  }
  return v.theirs.state == CtfFlagState::carried ? CtfRole::escort : CtfRole::attack;
}

bool ctf_arms_first(CtfRole r, float arms) {
  return arms < kCtfArmed && r != CtfRole::carry && r != CtfRole::recover && r != CtfRole::none;
}

bool ctf_target(const CtfView& v, const std::vector<CtfMember>& team, size_t me, CtfRole r,
                sh::Vec3f& out) {
  switch (r) {
    case CtfRole::carry:
      // Home, unless its own flag is away and its carrier is known: then after him.
      if (v.ours.state == CtfFlagState::carried && v.ours.at_known) {
        out = carrier_at(v.ours, team);
        return true;
      }
      out = v.ours.base;
      return true;
    case CtfRole::escort: {
      // A mate out of sight takes their flag home: met there (where he waits while its own flag
      // is away). After the flag's last seen place instead, escorts stood on the empty stand he
      // took it from for half a minute.
      bool seen = false;
      for (const CtfMember& m : team) seen |= m.entity == v.theirs.carrier && m.known;
      out = seen ? carrier_at(v.theirs, team) : v.ours.base;
      return true;
    }
    case CtfRole::defend:
      out = v.ours.base;
      return true;
    case CtfRole::attack:
      out = v.theirs.at;
      return true;
    case CtfRole::recover:
      // A carrier out of sight takes the flag to his base: met on that way.
      out = v.ours.state == CtfFlagState::carried && !v.ours.at_known ? v.theirs.base
            : v.ours.state == CtfFlagState::carried                   ? carrier_at(v.ours, team)
                                                                      : v.ours.at;
      return true;
    case CtfRole::none:
      break;
  }
  (void)me;
  return false;
}

// THE FLAG CALLS, on teamsays and the voice: its own taking of their flag and its capture, its
// flag taken by an enemy it sees, a dropped flag of either side touched home. A mate who
// said the same words just before keeps it quiet (team_say); a call the team's pace holds back
// waits until it can be said, and gives way to a newer one.
void ctf_calls(Fighter& f, sh::Vec3f me, double t) {
  const CtfView& v = *f.ctf;
  // Dead, or on an item's errand, it saw none of the flags' moves in between: a flag it carried
  // seen home again may be one dropped and returned (QuakeWorld's carrier died, and "captured"
  // was called), so the flags are taken as they stand, and no call made off that gap.
  const bool fresh = f.ctf_calls_at >= 0 && t - f.ctf_calls_at < 0.5;
  f.ctf_calls_at = t;
  if (!fresh) {
    f.ctf_ours_was = v.ours.state;
    f.ctf_theirs_was = v.theirs.state;
  }
  const auto call = [&](const char* text, sh::Vec3f at) {
    f.ctf_call = text;
    f.ctf_call_at = at;
  };
  if (v.theirs.state == CtfFlagState::carried && f.ctf_theirs_was != CtfFlagState::carried &&
      v.theirs.carrier == f.slot + 1)
    call("i have the flag", me);
  else if (v.theirs.state == CtfFlagState::home && f.ctf_theirs_was == CtfFlagState::carried &&
           f.ctf_role == CtfRole::carry)
    call("captured", me);  // it carried it, and it went home: a capture
  else if (v.theirs.state == CtfFlagState::home && f.ctf_theirs_was == CtfFlagState::dropped)
    call("their flag is back", v.theirs.base);
  if (v.ours.state == CtfFlagState::carried && f.ctf_ours_was != CtfFlagState::carried &&
      v.ours.at_known)
    call("enemy has our flag", v.ours.at);
  else if (v.ours.state == CtfFlagState::home && f.ctf_ours_was == CtfFlagState::dropped)
    call("our flag is back", v.ours.base);  // touched home (carried home was their capture)
  f.ctf_ours_was = v.ours.state;
  f.ctf_theirs_was = v.theirs.state;
  if (!f.ctf_call.empty() && team_say(f, t, f.ctf_call, &f.ctf_call_at)) f.ctf_call.clear();
}

bool ctf_goal(Fighter& f, const BotView& s, const Stats& st, sh::Vec3f me, double t,
              ge::ai::Why* why) {
  (void)t;
  if (f.ctf == nullptr || !f.ctf->on || f.slot < 0) return false;
  // The team as this member's client sees it: itself and every mate it was told of.
  std::vector<CtfMember> team;
  size_t mine = 0;
  const uint32_t mates = f.team ? f.team->friends : 0u;
  for (int slot = 0; slot < 32; slot++) {
    if (slot != f.slot && (mates & (1u << slot)) == 0) continue;
    CtfMember m;
    m.entity = slot + 1;
    if (slot == f.slot) {
      mine = team.size();
      m.at = me;
      m.known = true;
    } else if (static_cast<size_t>(m.entity) < s.world.entities.size()) {
      const WorldEntity& e = s.world.entities[static_cast<size_t>(m.entity)];
      m.known = !e.free && e.modelindex != 0;
      m.at = e.origin;
    }
    team.push_back(m);
  }
  ctf_calls(f, me, t);
  const CtfRole r = ctf_role(*f.ctf, team, mine);
  if (r != f.ctf_role) f.stats.ctf_roles[static_cast<int>(r)]++;
  f.ctf_role = r;
  if (ctf_arms_first(r, own_might(st).arms)) {
    f.stats.ctf_arming++;
    return false;
  }
  sh::Vec3f to;
  if (!ctf_target(*f.ctf, team, mine, r, to)) return false;
  // At the base it keeps, the usual goals near it stand (items, the ways in).
  if (r == CtfRole::defend && apart(to, me) < 300) return false;
  const int32_t n = nav_nearest(*f.bot.pilot.pilot.g, to);
  if (n < 0) return false;
  // His part's place is a way through the map (`Fighter::objective`), so gone to past a drop with
  // no way back too: where a side drops out of its spawn rooms into the match, all of the map is
  // one, and refused, the whole side stood still.
  const int32_t kept = std::exchange(f.objective, n);
  fighter_parts::go_to(f, n, -1, to);
  f.objective = kept;
  // Without a way there, and steps given up on: those are forgiven, or he stands until he dies.
  // Such a map's ways are few, and one missed jump may close the last of them.
  if (Pilot& p = f.bot.pilot.pilot; p.mode == PilotMode::idle && p.route.empty() && !p.cut.empty())
    pilot_forgive(p, nav_nearest(*p.g, me), n);
  if (why) {
    why->decide("ctf");
    why->choose(ctf_role_name(r), "its part in the team's capture the flag");
  }
  return true;
}

namespace {

constexpr float kCtfHome = 800;  // a foe this near its own flag's base is fought there

bool carries_ours(const CtfView& v, const Contact& c) {
  return v.ours.state == CtfFlagState::carried && c.ent >= 1 && c.ent == v.ours.carrier;
}

}  // namespace

const Contact* ctf_foe(const Fighter& f, const Contact* c) {
  if (f.ctf == nullptr || !f.ctf->on) return c;
  for (const Contact& o : f.bot.senses.contacts)
    if (o.visible && carries_ours(*f.ctf, o)) return &o;
  return c;
}

bool ctf_fight(const Fighter& f, const Contact* c) {
  if (c == nullptr || f.ctf == nullptr || !f.ctf->on) return false;
  const CtfView& v = *f.ctf;
  if (carries_ours(v, *c)) return true;
  if (v.theirs.state == CtfFlagState::carried && v.theirs.carrier == f.slot + 1) return false;
  const sh::Vec3f at{static_cast<float>(c->seen.x), static_cast<float>(c->seen.y),
                     static_cast<float>(c->seen.z)};
  return c->visible && apart(at, v.ours.base) < kCtfHome;
}

}  // namespace ge::shooterbots
