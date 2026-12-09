// The trained bot's view made from a place in a map, a command as picks, scores as a command
// (net_view.hpp).
//
// ge:summary net_view's rays, floor drops, fall height, liquid depth, the match and the arms;
// ge:summary net_labels' nearest bins, net_action's smooth rates
// ge:keywords net-view net_view net_labels net_action rays floor-drop bins softmax
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_test.cpp
#include "shooterbots/net_view.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr double kRadians = 3.14159265358979323846 / 180.0;

float clamp2(float v) { return v < -2 ? -2.0f : v > 2 ? 2.0f : v; }

// A liquid by its harm: none 0, water 1/3, slime 2/3, lava 1.
float liquid(const sh::MoveWorld& world, sh::Vec3f p) {
  const int c = sh::water_contents(world, p);
  return c == sh::kContentsWater   ? 1.0f / 3
         : c == sh::kContentsSlime ? 2.0f / 3
         : c == sh::kContentsLava  ? 1.0f
                                   : 0.0f;
}

// The level unit vector `deg` degrees counter-clockwise from +x.
sh::Vec3f heading(double deg) {
  return {static_cast<float>(ge::core::libm::cos(deg * kRadians)),
          static_cast<float>(ge::core::libm::sin(deg * kRadians)), 0};
}

// Bin 0 is 0; then pairs (+, -) of `first` x 2^k.
float bin_rate(int bin, float first) {
  if (bin <= 0) return 0;
  const int k = (bin - 1) / 2;
  const float mag = first * static_cast<float>(1 << k);
  return (bin - 1) % 2 == 0 ? mag : -mag;
}

int nearest_bin(float rate, int bins, float first) {
  int best = 0;
  float best_d = rate < 0 ? -rate : rate;
  for (int b = 1; b < bins; ++b) {
    float d = rate - bin_rate(b, first);
    if (d < 0) d = -d;
    if (d < best_d) {
      best_d = d;
      best = b;
    }
  }
  return best;
}

int best_of(std::span<const float> s) {
  int best = 0;
  for (int i = 1; i < static_cast<int>(s.size()); ++i)
    if (s[static_cast<size_t>(i)] > s[static_cast<size_t>(best)]) best = i;
  return best;
}

// The bins in the order of their rates: ..., -2f, -f, 0, f, 2f, ...
int ordered_bin(int rank, int bins) {
  const int half = (bins - 1) / 2;
  if (rank == half) return 0;
  if (rank > half) return 2 * (rank - half - 1) + 1;  // positive, growing
  return 2 * (half - rank - 1) + 2;                   // negative, growing away from 0
}

// The best bin's rate and its two neighbours' (by rate), weighed by their shares of the three.
float smooth_rate(std::span<const float> s, float first) {
  const int bins = static_cast<int>(s.size());
  const int best = best_of(s);
  int rank = 0;
  for (int r = 0; r < bins; ++r)
    if (ordered_bin(r, bins) == best) rank = r;
  double sum = 0, mean = 0;
  for (int r = std::max(0, rank - 1); r <= std::min(bins - 1, rank + 1); ++r) {
    const int b = ordered_bin(r, bins);
    const double share = ge::core::libm::exp(static_cast<double>(s[static_cast<size_t>(b)]) -
                                             static_cast<double>(s[static_cast<size_t>(best)]));
    sum += share;
    mean += share * static_cast<double>(bin_rate(b, first));
  }
  return static_cast<float>(mean / sum);
}

}  // namespace

float net_yaw_bin(int bin) { return bin_rate(bin, 7.5f); }
float net_pitch_bin(int bin) { return bin_rate(bin, 15.0f); }

void net_view(const sh::MoveWorld& world, const NetSelf& self, std::span<float> out) {
  const sh::Vec3f ahead = heading(self.yaw);
  const sh::Vec3f left = {-ahead.y, ahead.x, 0};
  const sh::Vec3f flat = {self.velocity.x, self.velocity.y, 0};
  size_t n = 0;
  out[n++] = sh::dot(self.velocity, ahead) / 400.0f;
  out[n++] = sh::dot(self.velocity, left) / 400.0f;
  out[n++] = self.velocity.z / 400.0f;
  out[n++] = sh::length(flat) / 400.0f;
  const sh::HullTrace floor =
      sh::player_trace(world, self.origin, self.origin - sh::Vec3f{0, 0, 2});
  out[n++] = floor.fraction < 1 && floor.plane.normal.z >= 0.7f ? 1.0f : 0.0f;
  out[n++] = self.pitch / 90.0f;
  const size_t rays = n;
  for (int k = 0; k < kNetRays; ++k) {
    const sh::Vec3f dir = heading(static_cast<double>(self.yaw) + 15.0 * k);
    out[n++] = sh::player_trace(world, self.origin, self.origin + dir * kNetRayReach).fraction;
  }
  for (int k = 0; k < kNetDrops; ++k) {
    const sh::Vec3f dir = heading(static_cast<double>(self.yaw) + 45.0 * k);
    const float open = out[rays + static_cast<size_t>(3 * k)] * kNetRayReach;
    for (float want : {kNetDropNear, kNetDropFar}) {
      const sh::Vec3f over = self.origin + dir * std::min(want, open);
      const sh::HullTrace drop =
          sh::player_trace(world, over, over - sh::Vec3f{0, 0, kNetDropReach});
      out[n++] = drop.startsolid ? 0.0f : drop.fraction;
    }
  }
  for (const sh::Vec3f goal : {self.goal_near, self.goal_far}) {
    const sh::Vec3f to = goal - self.origin;
    out[n++] = clamp2(sh::dot(to, ahead) / 512.0f);
    out[n++] = clamp2(sh::dot(to, left) / 512.0f);
    out[n++] = clamp2(to.z / 512.0f);
  }
  // The ground round him, map coordinates nowhere (net_view.hpp's 52..105).
  const sh::HullTrace up = sh::player_trace(world, self.origin, self.origin + sh::Vec3f{0, 0, 128});
  out[n++] = up.startsolid ? 0.0f : up.fraction;
  const bool on = floor.fraction < 1 && !floor.startsolid;
  out[n++] = on ? sh::dot(floor.plane.normal, ahead) : 0.0f;
  out[n++] = on ? sh::dot(floor.plane.normal, left) : 0.0f;
  out[n++] = liquid(world, self.origin - sh::Vec3f{0, 0, 20});
  // Each cell's box is let down from as high as his head room allows (no more than 64), so a low
  // ceiling over him does not read as a wall ahead.
  const float top = up.startsolid ? 0.0f : std::min(64.0f, up.fraction * 128 - 1);
  constexpr int kMid = kNetGridSide / 2;
  for (int row = 0; row < kNetGridSide; ++row)
    for (int col = 0; col < kNetGridSide; ++col) {
      const float fwd = kNetGridStep * static_cast<float>(row - 1);
      const float side = kNetGridStep * static_cast<float>(kMid - col);
      const sh::Vec3f at = self.origin + ahead * fwd + left * side + sh::Vec3f{0, 0, top};
      const sh::HullTrace cell =
          sh::player_trace(world, at, at - sh::Vec3f{0, 0, top + kNetGridDepth});
      if (cell.startsolid) {
        out[n++] = 1.5f;
        out[n++] = 0;
        continue;
      }
      out[n++] = (cell.endpos.z - self.origin.z) / 64.0f;
      out[n++] = liquid(world, cell.endpos - sh::Vec3f{0, 0, 20});
    }
  // How high he is and how deep he is in (106..107).
  const sh::HullTrace fall =
      sh::player_trace(world, self.origin, self.origin - sh::Vec3f{0, 0, kNetFallReach});
  out[n++] = fall.startsolid ? 0.0f : fall.fraction * kNetFallReach / 512.0f;
  int depth = 0;
  for (const float z : {-23.0f, 0.0f, 22.0f}) {  // his feet, his waist, his eyes
    if (liquid(world, self.origin + sh::Vec3f{0, 0, z}) <= 0) break;
    depth++;
  }
  out[n++] = static_cast<float>(depth) / 3.0f;
  // The match (108..117).
  const NetMatch& m = self.match;
  for (const NetMode mode : {NetMode::duel, NetMode::two, NetMode::four, NetMode::ffa})
    out[n++] = m.mode == mode ? 1.0f : 0.0f;
  out[n++] = m.scored ? clamp2(static_cast<float>(m.lead) / 20.0f) : 0.0f;
  out[n++] = m.scored ? 1.0f : 0.0f;
  const bool timed = m.left_s >= 0;
  out[n++] = timed ? static_cast<float>(std::min(m.left_s / 1200.0, 1.0)) : 0.0f;
  out[n++] = timed ? 1.0f : 0.0f;
  const bool ranked = m.scored && m.players >= 2;
  out[n++] = ranked ? static_cast<float>(m.rank) / static_cast<float>(m.players - 1) : 0.0f;
  out[n++] = m.scored ? clamp2(static_cast<float>(m.own_lead) / 20.0f) : 0.0f;
  // His arms (118..131).
  const NetArms& a = self.arms;
  out[n++] = a.known ? 1.0f : 0.0f;
  for (int slot = 2; slot <= kNetWeaponSlots; ++slot)
    out[n++] = a.known && (a.owned >> (slot - 2) & 1u) != 0 ? 1.0f : 0.0f;
  for (const int v : {a.shells, a.nails, a.rockets, a.cells, a.health, a.armour})
    out[n++] = a.known ? std::min(static_cast<float>(v) / 100.0f, 2.0f) : 0.0f;
  // His team's words (132..156): each part by its age, 0 once stale or never said.
  const NetTalk& k = self.talk;
  const auto fresh = [&](double at, double within) { return at >= 0 && self.now - at < within; };
  const auto age = [&](double at, double within) {
    return static_cast<float>((self.now - at) / within);
  };
  const auto per100 = [](int v) {
    return v >= 0 ? std::min(static_cast<float>(v) / 100.0f, 2.0f) : 0.0f;
  };
  const bool status = fresh(k.status_t, kNetTalkFreshS);
  out[n++] = status ? 1.0f : 0.0f;
  out[n++] = status ? age(k.status_t, kNetTalkFreshS) : 0.0f;
  out[n++] = status ? per100(k.health) : 0.0f;
  out[n++] = status ? per100(k.armour) : 0.0f;
  out[n++] = status && k.rl ? 1.0f : 0.0f;
  out[n++] = status && k.lg ? 1.0f : 0.0f;
  out[n++] = status ? per100(k.ammo) : 0.0f;
  out[n++] = status && k.quad_on ? 1.0f : 0.0f;
  const bool alarm = fresh(k.alarm_t, kNetTalkFreshS) && k.alarm != NetTalk::Alarm::none;
  out[n++] = alarm ? 1.0f : 0.0f;
  out[n++] = alarm ? age(k.alarm_t, kNetTalkFreshS) : 0.0f;
  for (const NetTalk::Alarm kind : {NetTalk::Alarm::danger, NetTalk::Alarm::enemy,
                                    NetTalk::Alarm::safe, NetTalk::Alarm::coming})
    out[n++] = alarm && k.alarm == kind ? 1.0f : 0.0f;
  out[n++] = alarm && k.enemies >= 0 ? std::min(static_cast<float>(k.enemies) / 4.0f, 2.0f) : 0.0f;
  out[n++] = alarm && k.power ? 1.0f : 0.0f;
  // A timer: the seconds left now (an item due back a little ago still counts), over 60.
  const double due = k.secs - (self.now - k.timer_t);
  const bool timer = fresh(k.timer_t, kNetTimerFreshS) && k.secs >= 0 && due > -10;
  out[n++] = timer ? 1.0f : 0.0f;
  out[n++] = timer ? std::clamp(static_cast<float>(due / 60.0), -1.0f, 2.0f) : 0.0f;
  for (const NetTalk::Timed kind :
       {NetTalk::Timed::quad, NetTalk::Timed::pent, NetTalk::Timed::armour, NetTalk::Timed::mega})
    out[n++] = timer && k.timed == kind ? 1.0f : 0.0f;
  const bool plan = fresh(k.plan_t, kNetPlanFreshS);
  for (const Plan kind : {Plan::take, Plan::camp, Plan::free})
    out[n++] = plan && k.plan == kind ? 1.0f : 0.0f;
  // The places his team named (157..196), newest first, each where it is from him.
  for (const NetTalk::Named& s : k.spots) {
    const bool said = fresh(s.t, kNetTalkFreshS);
    const sh::Vec3f to = s.at - self.origin;
    out[n++] = said ? 1.0f : 0.0f;
    out[n++] = said ? clamp2(sh::dot(to, ahead) / 1024.0f) : 0.0f;
    out[n++] = said ? clamp2(sh::dot(to, left) / 1024.0f) : 0.0f;
    out[n++] = said ? clamp2(to.z / 1024.0f) : 0.0f;
    for (const NetTalk::Spot kind : {NetTalk::Spot::ours, NetTalk::Spot::lost, NetTalk::Spot::enemy,
                                     NetTalk::Spot::help, NetTalk::Spot::coming})
      out[n++] = said && s.spot == kind ? 1.0f : 0.0f;
    out[n++] = said ? age(s.t, kNetTalkFreshS) : 0.0f;
  }
}

bool net_spot_of(const Said& said, NetTalk::Spot& out) {
  switch (said.kind) {
    case SayKind::safe:
    case SayKind::took:
    case SayKind::report:
      out = NetTalk::Spot::ours;
      return true;
    case SayKind::lost:
      out = NetTalk::Spot::lost;
      return true;
    case SayKind::enemy:
    case SayKind::enemy_power:
      out = NetTalk::Spot::enemy;
      return true;
    case SayKind::help:
      out = NetTalk::Spot::help;
      return true;
    case SayKind::coming:
      out = NetTalk::Spot::coming;
      return true;
    default:
      return false;
  }
}

void net_hear(NetTalk& talk, const Said& said, double t, const sh::Vec3f* at) {
  NetTalk::Spot spot = NetTalk::Spot::ours;
  if (at != nullptr && net_spot_of(said, spot)) {
    // The newest first; the same place said again moves up (a place within 128 units is one).
    size_t last = talk.spots.size() - 1;
    for (size_t i = 0; i < talk.spots.size(); ++i) {
      const sh::Vec3f d = talk.spots[i].at - *at;
      if (talk.spots[i].t >= 0 && sh::dot(d, d) < 128.0f * 128.0f) {
        last = i;
        break;
      }
    }
    for (size_t i = last; i > 0; --i) talk.spots[i] = talk.spots[i - 1];
    talk.spots[0] = {*at, t, spot};
  }
  const SayStatus& st = said.status;
  if (said.kind == SayKind::report || st.health >= 0 || st.armor >= 0 || !st.weapon.empty()) {
    talk.status_t = t;
    talk.health = st.health;
    talk.armour = st.armor;
    talk.ammo = st.ammo;
    talk.rl = st.weapon == "rl";
    talk.lg = st.weapon == "lg";
    talk.quad_on = st.quad;
  }
  NetTalk::Alarm alarm = NetTalk::Alarm::none;
  switch (said.kind) {
    case SayKind::help:
    case SayKind::lost:
    case SayKind::trap:
      alarm = NetTalk::Alarm::danger;
      break;
    case SayKind::enemy:
    case SayKind::enemy_power:
      alarm = NetTalk::Alarm::enemy;
      break;
    case SayKind::safe:
    case SayKind::took:
      alarm = NetTalk::Alarm::safe;
      break;
    case SayKind::coming:
      alarm = NetTalk::Alarm::coming;
      break;
    default:
      break;
  }
  if (alarm != NetTalk::Alarm::none) {
    talk.alarm_t = t;
    talk.alarm = alarm;
    talk.enemies = said.enemies;
    talk.power = said.kind == SayKind::enemy_power;
  }
  if (said.kind == SayKind::timer && said.secs >= 0) {
    talk.timer_t = t;
    talk.secs = said.secs;
    const std::string& i = said.item;
    talk.timed = i == "quad"                           ? NetTalk::Timed::quad
                 : i == "pent"                         ? NetTalk::Timed::pent
                 : i == "ra" || i == "ya" || i == "ga" ? NetTalk::Timed::armour
                 : i == "mh"                           ? NetTalk::Timed::mega
                                                       : NetTalk::Timed::other;
  }
  if (said.kind == SayKind::plan && said.plan != Plan::none) {
    talk.plan_t = t;
    talk.plan = said.plan;
  }
}

const char* net_mode_name(NetMode mode) {
  switch (mode) {
    case NetMode::duel:
      return "duel";
    case NetMode::two:
      return "2on2";
    case NetMode::four:
      return "4on4";
    case NetMode::ffa:
      return "ffa";
    case NetMode::unknown:
      break;
  }
  return "unknown";
}

bool net_mode_of(std::string_view name, NetMode& out) {
  for (const NetMode m :
       {NetMode::duel, NetMode::two, NetMode::four, NetMode::ffa, NetMode::unknown})
    if (name == net_mode_name(m)) {
      out = m;
      return true;
    }
  return false;
}

namespace {
constexpr size_t kTurnAt = 11 + kNetFirePicks;  // the yaw head's first score
}  // namespace

NetLabels net_labels(const NetAction& a) {
  NetLabels l;
  l.pick = {3 * (a.forward + 1) + (a.side + 1), a.jump ? 1 : 0,
            a.fire < 0 || a.fire > kNetWeaponSlots ? kNetPickUnknown : a.fire,
            nearest_bin(a.yaw_rate, kNetYawBins, 7.5f),
            nearest_bin(a.pitch_rate, kNetPitchBins, 15.0f)};
  return l;
}

NetAction net_action(std::span<const float> s) {
  NetAction a;
  const int move = best_of(s.subspan(0, 9));
  a.forward = move / 3 - 1;
  a.side = move % 3 - 1;
  a.jump = best_of(s.subspan(9, 2)) == 1;
  a.fire = best_of(s.subspan(11, kNetFirePicks));
  a.yaw_rate = smooth_rate(s.subspan(kTurnAt, kNetYawBins), 7.5f);
  a.pitch_rate = smooth_rate(s.subspan(kTurnAt + kNetYawBins, kNetPitchBins), 15.0f);
  return a;
}

namespace {

// A bin drawn by the softmax of `s`.
int drawn_of(std::span<const float> s, core::Rng& rng) {
  const int best = best_of(s);
  double sum = 0;
  for (float v : s)
    sum += ge::core::libm::exp(static_cast<double>(v) -
                               static_cast<double>(s[static_cast<size_t>(best)]));
  double u = core::next(rng) * sum;
  for (int i = 0; i < static_cast<int>(s.size()); ++i) {
    u -= ge::core::libm::exp(static_cast<double>(s[static_cast<size_t>(i)]) -
                             static_cast<double>(s[static_cast<size_t>(best)]));
    if (u < 0) return i;
  }
  return best;
}

}  // namespace

NetAction net_draw(std::span<const float> s, core::Rng& rng) {
  NetAction a;
  const int move = drawn_of(s.subspan(0, 9), rng);
  a.forward = move / 3 - 1;
  a.side = move % 3 - 1;
  a.jump = drawn_of(s.subspan(9, 2), rng) == 1;
  a.fire = drawn_of(s.subspan(11, kNetFirePicks), rng);
  a.yaw_rate = net_yaw_bin(drawn_of(s.subspan(kTurnAt, kNetYawBins), rng));
  a.pitch_rate = net_pitch_bin(drawn_of(s.subspan(kTurnAt + kNetYawBins, kNetPitchBins), rng));
  return a;
}

}  // namespace ge::shooterbots
