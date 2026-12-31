// THE CREATURES' ATTACKS HANDED TO THE ENGINE'S PASSES (client/effects/creature_fx.hpp,
// r_missiles): each glob, splat, swing and tether lit by the room it is in, as the wall beside it
// is, and the light's way taken from the map's lamps that reach it.
//
// ge:summary The creatures' attacks lit by the room and handed to the engine's passes
// ge:keywords creatures monsters prepare_world_creatures draw_world_creatures glob splat gather
// ge:keywords swipe tether r_missiles light
// ge:skill render shooter
#include "shooters_edge/client/world/world_draw_creatures.hpp"

#include "prof/zones.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;

namespace {

constexpr double kRewindS = 1;     // a clock run back this far is another moment
constexpr double kSwingKeptS = 1;  // a swing not laid for this long is over
constexpr float kLeastLight = 0.06f;
// The rooms' painted walls are several times darker than what they are painted as, and the living
// light is as much brighter to show them: flesh and acid have their own true colours, and at all of
// that light they glowed on the wall they hit.
constexpr float kFaceShare = 0.2f, kAirShare = 0.7f;

// A pass made in the middle of play, by the first thing that needs it.
template <typename Make>
void make_now(ge::gpu::Device& d, WorldDraw& f, bool& made, Make&& make) {
  GE_ZONE("load.creatures");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  make();
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  made = true;
}

// The light on a thing in the air at `at`, and the way most of it comes.
void light_in_air(WorldDraw& f, const double at[3], float light[3], float toward[3]) {
  constexpr double kUp[3] = {0, 1, 0};
  gas_light_at(f, at, light);
  const float share = lit_living(f) ? kAirShare : 1;
  for (int k = 0; k < 3; ++k) light[k] = std::max(light[k] * share, kLeastLight);
  lamps_from(f, at, kUp, toward);
}

// The same for a film on the face at `at` with its front to `normal`: lit as that face is.
void light_on_face(WorldDraw& f, const double at[3], const double normal[3], float light[3],
                   float toward[3]) {
  if (!lit_living(f)) {
    light_in_air(f, at, light, toward);
  } else {
    living_light_at(f, at, normal, light);
    for (int k = 0; k < 3; ++k) light[k] = std::max(light[k] * kFaceShare, kLeastLight);
  }
  lamps_from(f, at, normal, toward);
}

void make_globs(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_globs(d, f.pipelines, f.creatures.globs, f.layout);
}
void make_splats(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_splats(d, f.pipelines, f.creatures.splats, f.layout);
}
void make_gathers(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_gathers(d, f.pipelines, f.creatures.gathers, f.layout);
}
void make_swipes(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_swipes(d, f.pipelines, f.creatures.swipes, f.layout);
}
void make_tethers(ge::gpu::Device& d, WorldDraw& f) {
  gr::create_tethers(d, f.pipelines, f.creatures.tethers, f.layout);
}

void lay_swings(WorldDraw& f, const FxFrame& fx, double t) {
  CreatureDraw& c = f.creatures;
  for (const SwungEdge& e : fx.creatures.swings) {
    auto [it, fresh] = c.swings.try_emplace(e.id);
    if (fresh) it->second.id = gr::begin_swipe(c.swipes, *e.look, uint32_t(e.id) * 2654435761u);
    it->second.laid = t;
    gr::SwipeNode n = e.node;
    float toward[3];
    light_in_air(f, n.tip, n.light, toward);
    gr::lay_swipe(c.swipes, it->second.id, n);
  }
  std::erase_if(c.swings, [&](const auto& kv) {
    return t < kv.second.laid || t - kv.second.laid > kSwingKeptS;
  });
}

}  // namespace

void create_world_creatures(ge::gpu::Device& d, WorldDraw& f) {
  make_globs(d, f);
  make_splats(d, f);
  make_gathers(d, f);
  make_swipes(d, f);
  make_tethers(d, f);
  CreatureDraw& c = f.creatures;
  c.globs_made = c.splats_made = c.gathers_made = c.swipes_made = c.tethers_made = true;
}

void bind_world_creatures(ge::gpu::Device& d, WorldDraw& f) {
  CreatureDraw& c = f.creatures;
  if (c.globs_made) gr::bind_glob_targets(d, c.globs, f.targets);
  if (c.splats_made) gr::bind_splat_targets(d, c.splats, f.targets);
  if (c.gathers_made) gr::bind_gather_targets(d, c.gathers, f.targets);
  if (c.swipes_made) gr::bind_swipe_targets(d, c.swipes, f.targets);
  if (c.tethers_made) gr::bind_tether_targets(d, c.tethers, f.targets);
}

void prepare_world_creatures(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                             const gr::FrameView& view) {
  CreatureDraw& c = f.creatures;
  const CreatureFrame& now = fx.creatures;
  const bool rewound = view.time_s < c.at - kRewindS;
  c.at = view.time_s;
  bool made = false;
  const auto need = [&](bool any, bool& have, void (*make)(ge::gpu::Device&, WorldDraw&)) {
    if (!any || have) return;
    make_now(d, f, have, [&] { make(d, f); });
    made = true;
  };
  need(!now.globs.empty(), c.globs_made, make_globs);
  need(!now.splats.empty(), c.splats_made, make_splats);
  need(!now.gathers.empty(), c.gathers_made, make_gathers);
  need(!now.swings.empty(), c.swipes_made, make_swipes);
  need(!now.tethers.empty(), c.tethers_made, make_tethers);
  if (made) bind_world_creatures(d, f);
  if (c.globs_made) {
    thread_local std::vector<gr::Glob> lit;
    lit.assign(now.globs.begin(), now.globs.end());
    for (gr::Glob& g : lit) light_in_air(f, g.at, g.light, g.toward);
    gr::prepare_globs(d, c.globs, lit, view);
  }
  if (c.splats_made) {
    if (rewound) gr::clear_splats(c.splats);
    for (gr::Splat p : now.splats) {
      light_on_face(f, p.at, p.normal, p.light, p.toward);
      gr::add_splat(c.splats, p);
    }
    gr::prepare_splats(d, c.splats, view);
  }
  if (c.gathers_made) gr::prepare_gathers(d, c.gathers, now.gathers, view);
  if (c.swipes_made) {
    if (rewound) {
      gr::clear_swipes(c.swipes);
      c.swings.clear();
    }
    lay_swings(f, fx, view.time_s);
    gr::prepare_swipes(d, c.swipes, view);
  }
  if (c.tethers_made) {
    thread_local std::vector<gr::Tether> lit;
    lit.assign(now.tethers.begin(), now.tethers.end());
    for (gr::Tether& r : lit) {
      const double mid[3] = {0.5 * (r.from[0] + r.to[0]), 0.5 * (r.from[1] + r.to[1]),
                             0.5 * (r.from[2] + r.to[2])};
      light_in_air(f, mid, r.light, r.toward);
    }
    gr::prepare_tethers(d, c.tethers, lit, view);
  }
}

void draw_world_splats(const WorldDraw& f, gr::OverPass& marks) {
  const CreatureDraw& c = f.creatures;
  if (c.splats_made && gr::splats_live(c.splats))
    gr::draw_splat_films(c.splats, f.pipelines, marks, f.frame);
}

void draw_world_creatures(const WorldDraw& f, gr::OverPass& over) {
  const CreatureDraw& c = f.creatures;
  if (c.splats_made && gr::splats_live(c.splats))
    gr::draw_splat_thrown(c.splats, f.pipelines, over, f.frame);
  if (c.globs_made && c.globs.count > 0) gr::draw_globs(c.globs, f.pipelines, over, f.frame);
  if (c.tethers_made && c.tethers.count > 0)
    gr::draw_tethers(c.tethers, f.pipelines, over, f.frame);
  if (c.swipes_made && gr::swipes_live(c.swipes))
    gr::draw_swipes(c.swipes, f.pipelines, over, f.frame);
  if (c.gathers_made && c.gathers.count > 0)
    gr::draw_gathers(c.gathers, f.pipelines, over, f.frame);
}

}  // namespace shooters_edge::client::detail::world_draw
