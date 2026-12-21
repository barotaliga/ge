// Keeping an area safe (spam.hpp): the spots, where each is fired from, the rocket.
//
// ge:summary Rockets at the ways in: a holder's at the spots near his area, anyone's at news
// ge:keywords spam spam_init spam_plan spam_fire teleport-destination power-spawn
// ge:keywords spam_news_look spam_news_fire hot_spam_targets
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/spam.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/brain/map_plan.hpp"
#include "bot/brain/mind.hpp"
#include "bot/brain/team.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;

constexpr float kMateClear = 300;  // never a spot a teammate is believed this near, units
constexpr float kNewsOn = 0.995f;  // the view this near the way in (the cosine: about 6 degrees)

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

bool clear(const ge::shooterbots::BotView& s, sh::Vec3f from, sh::Vec3f to) {
  return sh::trace_move(s.sv, from, {}, {}, to, sh::kTraceNoMonsters, -1).fraction >= 1;
}

// (`duelhunt`) In a duel or a 2on2, the show-up rocket's gap shortens with the rockets carried
// (Niclas 2026-12-20: "the more rockets, the more spamming rockets at entries where players
// usually are seen"): `kShowGap_s` up to `kShowRockets`, down to half of it at twice that.
double show_gap_s(const Fighter& f, const Stats& st) {
  if (!f.features[Feature::duelhunt] || !small_match(f)) return kShowGap_s;
  const double rockets = std::max(1.0, static_cast<double>(launcher_rounds(st)));
  return kShowGap_s * std::clamp(kShowRockets / rockets, 0.5, 1.0);
}

// The map's own spots (teleporters' exits, the powers' spawns): the hot file's after them are
// fired at only from where the holder stands (`show_spot`), never walked out for.
size_t own_spots(const Fighter& f) { return std::min(f.spam_hot, f.spam_spots.size()); }

// Per spot, the node within the leash of `area` that sees it from the right range, nearest the
// area (-1 where none does).
void find_from(Fighter& f, const ge::shooterbots::BotView& s, int32_t area) {
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const sh::Vec3f home = f.items[static_cast<size_t>(area)].at;
  f.spam_from.assign(own_spots(f), -1);
  for (size_t k = 0; k < f.spam_from.size(); k++) {
    const sh::Vec3f spot = f.spam_spots[k];
    if (dist(spot, home) < kSpamNear) continue;  // the area's own door: held, not fired at
    float best = kLeash;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float d_home = dist(o, home);
      if (d_home >= best) continue;
      const float d = dist(o, spot);
      if (d < kSpamNear || d > kSpamFar) continue;
      if (!clear(s, {o.x, o.y, o.z + 22}, spot)) continue;
      best = d_home;
      f.spam_from[k] = static_cast<int32_t>(n);
    }
  }
  f.spam_for = area;
}

}  // namespace

void spam_init(Fighter& f, const char* entities) {
  f.spam_spots.clear();
  f.spam_from.clear();
  f.spam_for = f.spam_node = f.spam_spot = -1;
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  if (entities && sb::parse_entity_text(entities, blocks, error)) {
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      sh::Vec3f at;
      if (cn && std::strcmp(cn, "info_teleport_destination") == 0 &&
          parse_vec(sb::block_value(b, "origin"), at))
        f.spam_spots.push_back({at.x, at.y, at.z - 8});  // the floor under where one comes out
    }
  }
  for (const ItemSpot& it : f.items)
    if (it.kind == ItemKind::quad || it.kind == ItemKind::pent)
      f.spam_spots.push_back({it.at.x, it.at.y, it.at.z + 8});
}

std::vector<sh::Vec3f> hot_camp_spots(const HotSpots& hot) {
  const std::vector<HotPoint> points = layer_points(hot, HotLayer::attack);
  std::vector<sh::Vec3f> out;
  for (const HotSpot& spot : cluster_points(points, kHotMerge))
    if (out.size() < kCampMost && spot.kills >= kCampKills) out.push_back(spot.at);
  return out;
}

std::vector<NavTrick> hot_tricks(const HotSpots& hot) {
  struct Jump {
    sh::Vec3f from, to;
    int made = 0;
  };
  std::vector<Jump> jumps;
  for (const HotEvent& e : hot.events) {
    if (e.kind != HotKind::jump || e.what != "rocket") continue;
    Jump* same = nullptr;
    for (Jump& j : jumps)
      if (dist(j.from * (1.0f / static_cast<float>(j.made)), e.from) < kHotJumpMerge &&
          dist(j.to * (1.0f / static_cast<float>(j.made)), e.at) < kHotJumpMerge) {
        same = &j;
        break;
      }
    if (!same) same = &jumps.emplace_back();
    same->from = same->from + e.from;  // sums: the mean is the sum over `made`
    same->to = same->to + e.at;
    same->made++;
  }
  std::stable_sort(jumps.begin(), jumps.end(),
                   [](const Jump& a, const Jump& b) { return a.made > b.made; });
  std::vector<NavTrick> out;
  for (const Jump& j : jumps) {
    if (j.made < kHotJumpLeast || out.size() >= 2 * kHotJumpMost) break;
    const float share = 1.0f / static_cast<float>(j.made);
    for (const bool back : {false, true}) {
      NavTrick t;
      t.from = j.from * share;
      t.to = j.to * share;
      t.back = back;
      t.pitch = kHotJumpPitch;
      t.level = 1;
      t.hot = true;
      out.push_back(t);
    }
  }
  return out;
}

bool hot_jump_ok(const Fighter& f, float life) {
  return f.mind.players > 2 && (!small_match(f) || life >= kHotJumpTwosLife);
}

bool hold_camp(Fighter& f, int32_t area, double t) {
  if (!f.hot_camps || !f.features[Feature::hotcamp] || area < 0 || !f.bot.pilot.pilot.g ||
      !small_match(f))
    return false;
  const ItemSpot& it = f.items[static_cast<size_t>(area)];
  const double leave_s = f.mind.players > 2 ? kCampTwos_s : kCampDuel_s;
  if (it.present || it.back_at - t < leave_s) return false;
  const sh::Vec3f* best = nullptr;
  for (const sh::Vec3f& c : *f.hot_camps)
    if (dist(c, it.at) < kCampNear && (!best || dist(c, it.at) < dist(*best, it.at))) best = &c;
  if (!best) return false;
  const int32_t node = sb::nav_nearest(*f.bot.pilot.pilot.g, *best);
  if (node < 0) return false;
  fighter_parts::go_to(f, node);
  if (f.team) f.team->stats.hot_camps++;
  return true;
}

std::vector<sh::Vec3f> hot_spam_targets(const HotSpots& hot) {
  std::vector<HotPoint> points;
  for (const HotEvent& e : hot.events) {
    if (e.kind != HotKind::hit && e.kind != HotKind::kill) continue;
    HotPoint p;
    p.at = e.at;
    p.kill = e.kind == HotKind::kill;
    p.weight = p.kill ? kKillWeight : static_cast<float>(e.damage);
    points.push_back(p);
  }
  std::vector<sh::Vec3f> out;
  for (const HotSpot& spot : cluster_points(points, kHotMerge)) {
    if (out.size() >= kHotMost) break;
    if (spot.count < kHotLeast) continue;
    out.push_back({spot.at.x, spot.at.y, spot.at.z - 20});  // the floor: the blast at the feet
  }
  return out;
}

bool spam_plan(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, double t) {
  f.spam_node = f.spam_spot = -1;
  const int32_t area = f.mind.claim;
  if (!f.team || f.camp != MapSense::expert || f.role != Role::hold || area < 0) return false;
  if (f.mode != FightMode::roam || own_spots(f) == 0) return false;
  if (launcher_rounds(st) < kSpamRockets || !has_launcher(st)) return false;
  const ItemSpot& it = f.items[static_cast<size_t>(area)];
  // Its item gone, timed, and not due for a while: a moment to spare.
  if (it.present || !it.timed || it.back_at - t < kSpamBack_s) return false;
  if (f.spam_for != area) find_from(f, s, area);
  // The spot whose firing place is nearest the area, and no teammate believed near it; the spots
  // taken in turn, one a few rockets, so every way in is kept.
  const size_t n = own_spots(f);
  const size_t start = static_cast<size_t>(f.stats.spam_shots / 3) % n;
  for (size_t j = 0; j < n; j++) {
    const size_t k = (start + j) % n;
    const int32_t from = f.spam_from[k];
    if (from < 0 || (f.reach_at >= 0 && !f.reach.reached(from))) continue;
    bool mate = false;
    for (const Mate& m : f.mind.mates)
      mate |= t - m.at_t < kExpertMateFresh_s && dist(m.at, f.spam_spots[k]) < kMateClear;
    if (mate) continue;
    f.spam_node = from;
    f.spam_spot = static_cast<int32_t>(k);
    return true;
  }
  return false;
}

bool spam_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
               sh::MoveCmd& cmd) {
  if (f.spam_node < 0 || f.spam_spot < 0 || f.bot.aiming) return false;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  if (dist(self, g.nodes[static_cast<size_t>(f.spam_node)].origin) > 96) return false;
  if (!holds_launcher(st)) {
    if (t - f.impulse_at >= 0.5) f.want_weapon = launcher_number(*st.arsenal);
    return false;
  }
  const sh::Vec3f eye{self.x, self.y, self.z + 22};
  const sh::Vec3f spot = f.spam_spots[static_cast<size_t>(f.spam_spot)];
  const sh::Vec3f d = spot - eye;
  const double flat = std::sqrt(static_cast<double>(d.x) * d.x + static_cast<double>(d.y) * d.y);
  cmd.angles.y = static_cast<float>(ge::core::libm::atan2(d.y, d.x) * (180.0 / ge::core::kPi));
  cmd.angles.x = static_cast<float>(-ge::core::libm::atan2(d.z, flat) * (180.0 / ge::core::kPi));
  cmd.forward = cmd.side = 0;
  f.bot.set_by = "spam";
  if (t - f.spam_fired < kSpamGap_s) return false;
  // (`blastsafe`) never a burst at its own feet
  if (blast_bursts_near(f, s, me, cmd.angles,
                        static_cast<float>(std::sqrt(flat * flat + d.z * d.z)) + 64))
    return false;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  f.spam_fired = t;
  f.stats.spam_shots++;
  f.team->stats.spam_shots++;
  return true;
}

namespace {

// (`spamshow`) The show-up spot to fire at with no news: in sight from `eye` at a rocket's range,
// no teammate near it, not the last one fired at lately, and the nearest to the way it runs
// (within kShowAhead): false when none.
bool show_spot(Fighter& f, const ge::shooterbots::BotView& s, sh::Vec3f eye, int32_t area, double t,
               sh::Vec3f& spot) {
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const double yaw = static_cast<double>(f.bot.pilot.pilot.yaw);
  double best = kHotAhead;  // the widest a spot is taken at
  bool found = false;
  const auto consider = [&](sh::Vec3f aim, double ahead) {
    const float d = dist(aim, eye);
    if (d < kSpamNear || d > kSpamFar) return;
    if (t - f.show_last_t < kShowAgain_s && dist(aim, f.show_last) < 64) return;
    double off = ge::core::libm::atan2(static_cast<double>(aim.y - eye.y),
                                       static_cast<double>(aim.x - eye.x)) *
                     (180 / ge::core::kPi) -
                 yaw;
    while (off > 180) off -= 360;
    while (off < -180) off += 360;
    if (std::fabs(off) >= std::min(best, ahead)) return;
    for (const Mate& m : f.mind.mates)
      if (t - m.at_t < kExpertMateFresh_s && dist(m.at, aim) < kMateClear) return;
    if (!clear(s, eye, aim)) return;
    best = std::fabs(off);
    spot = aim;
    found = true;
  };
  if (area >= 0)
    for (const int32_t e : f.plan->areas[static_cast<size_t>(area)].entries) {
      const sh::Vec3f o = g.nodes[static_cast<size_t>(e)].origin;
      consider({o.x, o.y, o.z - 20}, kShowAhead);  // the floor there: the blast reaches the feet
    }
  for (size_t k = 0; k < f.spam_spots.size(); k++)
    consider(f.spam_spots[k], k < f.spam_hot ? kShowAhead : kHotAhead);
  for (const ItemSpot& it : f.items)
    if (key_item(it) || it.kind == ItemKind::mega)
      consider({it.at.x, it.at.y, it.at.z + 8}, kShowAhead);
  return found;
}

}  // namespace

void spam_news_look(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t) {
  f.news_on = false;
  f.show_on = false;
  // (se-team's `team.spamshow.*`) the first gate that keeps a carrier's show-up rocket off
  const auto gate = [&](int k) {
    if (has_launcher(st)) f.stats.show_gate[k]++;
  };
  if (!f.plan || f.escort.leader >= 0) return;
  if (f.mode != FightMode::roam) return gate(0);
  if (f.bot.aiming) return gate(1);
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  if (self.health <= 0 || self.waterlevel >= 2) return gate(9);
  // (`spamshow`) the launcher carried and not up: raised for a show-up spot's rocket (people raise
  // it to fire); news waits for it up
  const bool up = holds_launcher(st);
  if (!up && !(f.features[sb::Feature::spamshow] && has_launcher(st))) return gate(2);
  const float spare = kNewsRocketsMost - static_cast<float>(f.traits[sb::Trait::aggression]);
  if (launcher_rounds(st) < spare) return gate(3);
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const sh::Vec3f me_at = self.origin;
  const int32_t area = plan_area_of(*f.plan, sb::nav_nearest(g, me_at));
  if (area < 0) return gate(4);
  // The news: where an enemy was seen, heard or called out lately, or a teammate died, and when.
  struct News {
    sh::Vec3f at;
    double t;
  };
  std::vector<News> news;
  const Mind& mn = f.mind;
  if (t - mn.sighted_t < kNews_s) news.push_back({mn.sighted_at, mn.sighted_t});
  if (t - mn.enemy_t < kNews_s) news.push_back({mn.enemy_at, mn.enemy_t});
  for (const sb::Contact& c : f.bot.senses.contacts)
    if (ge::ai::known(c.heard) && ge::ai::age(c.heard, t) < kNews_s)
      news.push_back({{static_cast<float>(c.heard.x), static_cast<float>(c.heard.y),
                       static_cast<float>(c.heard.z)},
                      c.heard.at});
  for (const auto& [where, when] : f.danger)
    if (t - when < kNews_s) news.push_back({where, when});
  const sh::Vec3f eye{me_at.x, me_at.y, me_at.z + 22};
  // (`spamshow`) No news: a show-up spot ahead, now and then, with no one in sight.
  const auto show = [&] {
    if (t - f.spam_fired < show_gap_s(f, st)) return gate(6);
    for (const sb::Contact& c : f.bot.senses.contacts)
      if (c.visible) return gate(7);
    sh::Vec3f spot;
    if (!show_spot(f, s, eye, area, t, spot)) return gate(up ? 8 : 2);
    gate(up ? 10 : 2);
    if (!f.features[sb::Feature::spamshow]) return;
    if (!up) {
      if (t - f.impulse_at >= kRaiseGap_s) f.want_weapon = launcher_number(*st.arsenal);
      f.show_raise_t = t;  // `hide` lets it be a moment
    }
    f.news_on = f.show_on = true;
    f.news_spot = spot;
    f.bot.look = true;
    f.bot.look_at = spot;
    f.bot.look_by = "spamshow";
  };
  if (news.empty() || !up) {
    show();
    return;
  }
  // The way in nearest the freshest news beyond it, seen from here at a rocket's range.
  float best = 0;
  bool found = false;
  sh::Vec3f spot;
  double spot_t = 0;
  for (const int32_t e : f.plan->areas[static_cast<size_t>(area)].entries) {
    const sh::Vec3f o = g.nodes[static_cast<size_t>(e)].origin;
    const sh::Vec3f aim{o.x, o.y, o.z - 20};  // the floor there: the blast reaches the feet
    const float d = dist(aim, eye);
    if (d < kSpamNear || d > kSpamFar) continue;
    bool mate = false;
    for (const Mate& m : mn.mates)
      mate |= t - m.at_t < kExpertMateFresh_s && dist(m.at, o) < kMateClear;
    if (mate) continue;
    int seen = -1;  // the line to it: worked out once, when some news makes it worth it
    for (const News& n : news) {
      const float beyond = dist(n.at, o);
      if (beyond > kNewsNear || dist(n.at, me_at) <= dist(o, me_at)) continue;
      if (found && beyond >= best) continue;
      if (seen < 0) seen = clear(s, eye, aim) ? 1 : 0;
      if (seen == 0) break;
      found = true;
      best = beyond;
      spot = aim;
      spot_t = n.t;
    }
  }
  if (!found) {
    show();
    return;
  }
  if (spot_t != f.news_t) {
    f.news_t = spot_t;
    f.news_shots = 0;
  }
  gate(5);
  if (f.news_shots >= kNewsShots) return;
  if (f.features[sb::Feature::noback]) {
    // (`noback`, M18r.md 0w) Walking, a way in off behind the way walked is not turned to: the
    // back key is a chased fight's, not a walk's.
    const sb::PilotMode pm = f.bot.pilot.pilot.mode;
    if (pm == sb::PilotMode::walk || pm == sb::PilotMode::hop) {
      double off = ge::core::libm::atan2(static_cast<double>(spot.y - eye.y),
                                         static_cast<double>(spot.x - eye.x)) *
                       (180 / ge::core::kPi) -
                   static_cast<double>(f.bot.pilot.pilot.yaw);
      while (off > 180) off -= 360;
      while (off < -180) off += 360;
      if (std::fabs(off) > 100) return;
    }
  }
  f.news_on = true;
  f.news_spot = spot;
  f.bot.look = true;
  f.bot.look_at = spot;
  f.bot.look_by = "spam";
}

bool spam_news_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t, sh::MoveCmd& cmd) {
  if (!f.news_on || !holds_launcher(st) || t - f.spam_fired < kSpamGap_s) return false;
  const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
  const sh::Vec3f to = f.news_spot - sh::Vec3f{o.x, o.y, o.z + 22};
  const float d = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
  if (d < 1) return false;
  const sh::Vec3f fwd = sh::angle_vectors(cmd.angles).forward;
  // On it within a few degrees: the blast is wide, the hands need not be exact.
  if ((fwd.x * to.x + fwd.y * to.y + fwd.z * to.z) / d < kNewsOn) return false;
  if (blast_bursts_near(f, s, me, cmd.angles, d + 64)) return false;  // (`blastsafe`)
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  f.spam_fired = t;
  if (f.show_on) {
    f.show_last = f.news_spot;
    f.show_last_t = t;
    f.show_shots++;
  } else {
    f.news_shots++;
  }
  f.stats.spam_shots++;
  if (f.team) f.team->stats.spam_shots++;
  if (f.team && f.show_on)
    for (size_t k = f.spam_hot; k < f.spam_spots.size(); k++)
      if (dist(f.spam_spots[k], f.news_spot) < 1) {
        f.team->stats.hot_shots++;
        break;
      }
  return true;
}

}  // namespace ge::shooterbots
