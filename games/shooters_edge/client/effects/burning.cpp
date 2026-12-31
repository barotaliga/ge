// Every drawn body's burn by lava or slime (burning.hpp): the contents read, the lags stepped.
//
// ge:summary The bodies' burns stepped: each body's depth in lava or slime from the map's leaves
// ge:keywords scorches step_burning cell_at contents lava slime depth either-family
// ge:skill shooter render
#include "shooters_edge/client/effects/burning.hpp"

#include <algorithm>
#include <utility>

#include "bsp/survey.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace br = ge::bsp;

namespace {

// A player's box, units over its origin: the feet, the waist, the eyes.
constexpr float kFeetUnits = -20, kEyesUnits = 22;
constexpr double kPlayerHeightM = 1.4, kPlayerRadiusM = 0.35;
constexpr double kThingHeightM = 0.5, kThingRadiusM = 0.2;  // a gib, a head, a pack
constexpr double kMostStep = 0.1;                           // s: a longer gap is a pause
// The skin a burn leaves, toned down for the games: the char's reach at its blackest covers
// patches of the body, about two fifths of it, never the whole (the char's soot reaches every
// texel whose noise passes 1.15 - 1.1 x charred: 0.55 of it stops near the noise's middle), and the
// embers in its cracks glow a fifth as bright.
constexpr float kCharShare = 0.55f;
constexpr float kEmberShare = 0.2f;

}  // namespace

void step_burning(Burning& s, const br::Map& map, std::span<const Placed> placed, double t_s,
                  bool on, LevelAt level_at, const void* ctx) {
  s.births.clear();
  s.stirs.clear();
  s.fell_in.clear();
  if (s.last_s < 0 || t_s < s.last_s) {  // the first frame, or a seek back
    s.bodies.clear();
    s.natives.clear();
  }
  const double dt = std::min(std::max(t_s - s.last_s, 0.0), kMostStep);
  s.last_s = t_s;
  if (!on) {
    s.bodies.clear();
    s.natives.clear();
    return;
  }
  for (auto& [e, b] : s.bodies) b.seen = false;
  std::unordered_map<int, bool> natives;
  const gr::BodyBurnLook& look = gr::body_burn_look();
  for (const Placed& p : placed) {
    if (p.entity <= 0) continue;  // a static never burns
    const bool player = p.entity <= ge::shooter::kMaxClients;
    // How deep: the share of its samples in each liquid.
    double hot = 0, acid = 0;
    const float at[3][3] = {{p.origin.x, p.origin.y, p.origin.z + kFeetUnits},
                            {p.origin.x, p.origin.y, p.origin.z},
                            {p.origin.x, p.origin.y, p.origin.z + kEyesUnits}};
    const int samples = player ? 3 : 1;
    for (int k = 0; k < samples; ++k) {
      const br::Cell c = br::cell_at(map, at[player ? k : 1]);  // the leaf's, either family
      if (c == br::Cell::lava) hot += 1.0 / samples;
      if (c == br::Cell::slime) acid += 1.0 / samples;
    }
    // Already in it the first time it is seen: it lives there, and the liquid never burns it.
    const auto known = s.natives.find(p.entity);
    const bool native = known != s.natives.end() ? known->second : (hot > 0 || acid > 0);
    natives.emplace(p.entity, native);
    if (native) continue;
    auto found = s.bodies.find(p.entity);
    if (found == s.bodies.end()) {
      if (hot <= 0 && acid <= 0) continue;  // nothing to start
      Burning::Body fresh;
      fresh.scorch = gr::make_body_burn(static_cast<uint32_t>(p.entity) * 2654435761u);
      found = s.bodies.emplace(p.entity, fresh).first;
    }
    Burning::Body& b = found->second;
    b.seen = true;
    gr::step_body_burn(b.scorch, look, hot, acid, dt);
    const ge::camera::Vec3 o =
        engine_point({p.origin.x, p.origin.y, p.origin.z + (player ? kFeetUnits - 4 : 0.0f)});
    gr::BurnShape body;
    body.feet[0] = o.x, body.feet[1] = o.y, body.feet[2] = o.z;
    body.height_m = player ? kPlayerHeightM : kThingHeightM;
    body.radius_m = player ? kPlayerRadiusM : kThingRadiusM;
    body.heading = engine_heading(p.angles.y);
    if (dt > 0)
      for (int k = 0; k < 3; ++k) body.v[k] = (body.feet[k] - b.feet[k]) / dt;
    for (int k = 0; k < 3; ++k) b.feet[k] = body.feet[k];
    const double mid[3] = {o.x, o.y + body.height_m * 0.5, o.z};
    if (level_at != nullptr) body.level_y = level_at(ctx, mid);
    gr::body_burn_births(b.scorch, look, body, dt, s.births);
    const gr::BurnStir st = gr::body_burn_stir(b.scorch);
    if (st.heat > 0 || st.smoke > 0) {
      const double y = body.level_y > -1e8 ? body.level_y : mid[1];
      s.stirs.push_back({o.x, y, o.z, body.radius_m * 1.3, st.heat, st.smoke});
    }
    // In lava now and not a frame ago: it broke the crust where it went in.
    const bool in_lava = hot > 0;
    if (in_lava && !b.hot) {
      const double y = body.level_y > -1e8 ? body.level_y : mid[1];
      s.fell_in.push_back({o.x, y, o.z, body.radius_m * 1.8, 1, 0});
    }
    b.hot = in_lava;
  }
  s.natives = std::move(natives);  // the ones gone from the list forgotten (their numbers reused)
  // Gone from the list, or out and cold: dropped.
  std::erase_if(s.bodies, [](const auto& kv) {
    return !kv.second.seen || gr::body_burn_cold(kv.second.scorch);
  });
}

gr::MorphBurn burn_skin_of(const Burning& s, int entity) {
  const auto found = s.bodies.find(entity);
  if (found == s.bodies.end()) return {};
  const gr::BurnSkin k = gr::body_burn_skin(found->second.scorch);
  return {k.charred * kCharShare, k.embers * kEmberShare, k.etched, k.seed};
}

}  // namespace shooters_edge::client
