// The BSP renderer's frame prepared (bsp_draw.hpp): the lights picked for the view, the shadow
// cameras over them, the visible faces and the uniforms written.
//
// ge:summary The BSP renderer: a frame prepared (lights picked, shadow cameras, faces, uniforms)
// ge:keywords bsp renderer prepare-bsp point-light cube-shadow sun-shadow
// ge:skill bsp render
// ge:test tests/bsp_bsp_draw_test.cpp
#include "bsp/app/bsp_draw.hpp"

#include "bsp/app/atlas_pages.hpp"
#include "bsp/app/bsp_draw_internal.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/screen_box.hpp"

namespace ge::bsp::app {

using namespace detail::bsp_draw;

// A traced moving light that moved less than this since the last frame keeps its slot's history
// (BspDraw::rays), m: a blast stands still, a shot in flight starts afresh every frame.
constexpr float kRaysStillM = 0.02f;

// The leaves the eye sees, for the brush models, which mark no surface of the set.
struct ModelSight {
  const bsp::Map& map;
  const BspCull& cull;
  uint32_t leaf = ~0u, also = ~0u;  // the eye's; ~0u: every model may be seen

  bool gone(size_t model) const { return model < cull.moves.size() && cull.moves[model][3] > 0.5f; }
  bool stands(size_t model) const {  // where the map built it
    if (model >= cull.moves.size()) return true;
    const auto& at = cull.moves[model];
    return at[0] == 0 && at[1] == 0 && at[2] == 0 &&
           (model >= cull.turns.size() || std::fabs(cull.turns[model][3]) == 1.0f);
  }
  bool may_show(size_t model) const {
    if (leaf == ~0u || !stands(model)) return true;
    const bsp::Model& m = map.models[model];
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) lo[k] = m.mins[k] - 2, hi[k] = m.maxs[k] + 2;
    uint32_t in[64];
    const uint32_t n = box_leaves(map, lo, hi, in, 64);
    if (n > 64) return true;
    bool open = false;  // a leaf that isn't solid
    for (uint32_t i = 0; i < n; ++i) {
      const int32_t c = map.leaves[in[i]].cluster;
      if (c < 0) continue;
      open = true;
      if (cluster_sees(map, map.leaves[leaf].cluster, c) ||
          (also != ~0u && cluster_sees(map, map.leaves[also].cluster, c)))
        return true;
    }
    return !open;
  }
};

// THE SOFTWARE LOOK'S SEE-THROUGH LAYERS (BspDraw::over_layers): the see-through faces that face
// the eye, in the order Quake II's software renderer blended them: the brush models' faces first
// (the last model's before the others', each one's from its last face to its first, whatever lies
// behind what), then the world's from the farthest to the nearest (its tree walked back to front).
// Cut into layers: a face joins the first layer it can, never before a face it may cover on the
// screen (their boxes there meet): it goes in the layer after the last such one. Faces off the
// screen are left out. Past kOverLayers layers the rest share the last.
//
// Every layer costs its passes over the pixels it covers, so faces no pixel can show are left out
// too: those the map's visibility hides from the eye (this frame's set, bsp_cull.hpp, so after the
// cull), a brush model's when no leaf it touches is seen, and a model's that is gone. Each layer
// keeps the box of pixels its faces cover (`over_boxes`). `liquids`: a see-through
// liquid may be in the view, and goes with the first.
void over_layers(BspDraw& d, const Scene& s, const r::FrameView& view, bool by_sight,
                 bool liquids) {
  d.over_layers.clear();
  d.over_boxes.clear();
  if (d.staged.soft[3] < 0.5f) return;
  bool any = false;
  for (Kind k : {kGlass, kGlassThin, kWarpGlass, kWarpGlassThin})
    any = any || (drawn_here(d.options, k) && d.range[k][1] > 0);
  const bsp::Map& m = s.map;
  if (!any || m.models.empty() || m.node_surfaces.size() != m.nodes.size()) return;
  const int32_t width = d.mask ? int32_t(d.mask.GetWidth()) : 1;
  const int32_t height = d.mask ? int32_t(d.mask.GetHeight()) : 1;
  const r::Mat4 view_proj = r::camera_matrices(view, double(width) / height).view_proj;
  std::vector<std::vector<ScreenBox>> boxes;  // each layer's faces on the screen
  // What the screen shows of face `si` of brush model `mi` where the model stands now: empty unless
  // it is a see-through one facing the eye.
  const auto shown = [&](size_t si, size_t mi) {
    ScreenBox box;
    if (si >= s.face_runs.size() || si >= d.face_draws.size() || s.face_runs[si][1] < 3) return box;
    const uint32_t first = s.face_runs[si][0], count = s.face_runs[si][1];
    const DrawVertex& v = s.vertices[s.indices[first]];
    if ((kGlassKinds >> v.kind & 1u) == 0) return box;
    const bool moves = mi > 0 && mi < d.cull.moves.size();
    const bool turns = moves && mi < d.cull.turns.size() && d.cull.turns[mi][3] != 1.0f;
    const auto from_eye = [&](const float at[3], double to[3]) {
      float p[3] = {at[0], at[1], at[2]};
      if (turns) turned_point(d.cull.turns[mi], at, p);
      for (size_t a = 0; a < 3; ++a)
        to[a] = double(p[a]) + (moves ? double(d.cull.moves[mi][a]) : 0.0) - view.eye[a];
    };
    float nrm[3] = {v.nrm[0], v.nrm[1], v.nrm[2]};
    if (turns) turned_point(d.cull.turns[mi], v.nrm, nrm);
    double to[3];
    from_eye(v.pos, to);
    if (double(nrm[0]) * to[0] + double(nrm[1]) * to[1] + double(nrm[2]) * to[2] >= 0) return box;
    for (uint32_t i = first; i + 2 < first + count; i += 3) {
      std::array<double, 4> c[3];
      for (uint32_t k = 0; k < 3; ++k) {
        from_eye(s.vertices[s.indices[i + k]].pos, to);
        for (size_t row = 0; row < 4; ++row)
          c[k][row] = view_proj.m[0 + row] * to[0] + view_proj.m[4 + row] * to[1] +
                      view_proj.m[8 + row] * to[2] + view_proj.m[12 + row];
      }
      box.add(c, width, height);
    }
    return box;
  };
  // A face goes in the layer after the last one holding a face it may cover.
  const auto add = [&](size_t si, size_t mi) {
    const ScreenBox box = shown(si, mi);
    if (box.empty()) return;
    size_t at = boxes.size();
    while (at > 0 && std::none_of(boxes[at - 1].begin(), boxes[at - 1].end(),
                                  [&](const ScreenBox& b) { return b.meets(box); }))
      --at;
    at = std::min(at, kOverLayers - 1);
    if (at >= boxes.size()) {
      boxes.resize(at + 1);
      d.over_layers.resize(at + 1);
      d.over_boxes.resize(at + 1, {width, height, 0, 0});
    }
    d.over_layers[at].push_back(d.face_draws[si]);
    boxes[at].push_back(box);
    std::array<int32_t, 4>& all = d.over_boxes[at];
    const int32_t size[2] = {width, height};
    for (size_t k = 0; k < 2; ++k) {  // with two pixels to spare
      all[k] = std::min(all[k], std::max(int32_t(std::floor(box.lo[k])) - 2, 0));
      all[k + 2] = std::max(all[k + 2], std::min(int32_t(std::ceil(box.hi[k])) + 2, size[k]));
    }
  };
  // The eye in the map's frame (map.hpp's to_engine, back).
  const double eye[3] = {view.eye[0] / bsp::kUnitM, view.eye[2] / bsp::kUnitM,
                         view.eye[1] / bsp::kUnitM};
  const std::vector<uint8_t>& seen = d.cull.seen;
  by_sight = by_sight && seen.size() == m.surfaces.size();
  ModelSight sight{m, d.cull};
  if (by_sight && d.cull.eye_leaf < m.leaves.size() && m.leaves[d.cull.eye_leaf].cluster >= 0) {
    const float p[3] = {float(eye[0]), float(eye[1]), float(eye[2])};
    sight.leaf = d.cull.eye_leaf;
    sight.also = second_view_leaf(m, p, sight.leaf);
  }
  // The brush models' first, the last model's before the others', each one's faces from its last
  // to its first.
  for (size_t mi = m.models.size(); mi-- > 1;) {
    const bsp::Model& model = m.models[mi];
    if (sight.gone(mi) || !sight.may_show(mi)) continue;
    for (uint32_t k = model.surface_count; k-- > 0;) add(model.first_surface + k, mi);
  }
  // Then the world's, back to front: a node's far child, its own faces from the last to the first,
  // its near child.
  std::vector<std::pair<int32_t, bool>> stack;  // a node, and whether its far side is done
  stack.push_back({m.models[0].head_node, false});
  while (!stack.empty()) {
    const auto [node, done] = stack.back();
    stack.pop_back();
    if (node < 0 || size_t(node) >= m.nodes.size()) continue;
    const bsp::Node& n = m.nodes[size_t(node)];
    const bsp::Plane& p = m.planes[n.plane];
    const int near = eye[0] * p.n[0] + eye[1] * p.n[1] + eye[2] * p.n[2] - p.d >= 0 ? 0 : 1;
    if (!done) {
      stack.push_back({node, true});
      stack.push_back({n.child[1 - near], false});
      continue;
    }
    const bsp::Map::NodeSurfaces& own = m.node_surfaces[size_t(node)];
    const uint32_t first = own.first, count = own.count;  // apart: Scene::face_runs says why
    for (uint32_t k = count; k-- > 0;)
      if (!by_sight || (first + k < seen.size() && seen[first + k] != 0)) add(first + k, 0);
    stack.push_back({n.child[near], false});
  }
  // The see-through liquids go with the first layer, over the whole screen, and read its numbers.
  if (liquids && d.over_layers.empty()) d.over_layers.resize(1), d.over_boxes.resize(1);
  if (liquids) d.over_boxes[0] = {0, 0, width, height};
}

// The map's lights that throw a figure's shadow over the lightmaps (bsp.wgsl's figures_hidden),
// those before `moment` in the frame's, and where their shadows can fall (figure_cells.hpp).
void stage_figure_lights(gpu::Device& device, BspDraw& d, const r::FrameView& view, size_t moment) {
  GE_ZONE("bsp.figure_cells");
  std::array<FigureLight, kCasterLights> throwing;
  std::array<size_t, kCasterLights + 1> first{};  // each one's casters in `figure_ways`
  d.figure_ways.clear();
  const CasterRooms rooms(d.scene->map, d.caster_boxes);
  size_t n = 0;
  for (size_t i = 0; i < moment && n < throwing.size(); ++i) {
    const GpuLight& g = d.frame_lights[i];
    if (g.more[0] < 0 || g.info[0] < 0) continue;
    set4(d.staged.figure_lights[n * 2], g.pos[0], g.pos[1], g.pos[2], g.pos[3]);
    set4(d.staged.figure_lights[n * 2 + 1], double(i), g.more[0], g.more[3], 0);
    throwing[n] = {{g.pos[0], g.pos[1], g.pos[2]}, g.pos[3], g.more[1], {}};
    rooms.boxes_seen(g.pos, d.caster_boxes, &d.figure_boxes);
    caster_ways(g, d.figure_boxes, &d.figure_ways);
    first[++n] = d.figure_ways.size();
  }
  for (size_t i = 0; i < n; ++i)
    throwing[i].casters = std::span(d.figure_ways).subspan(first[i], first[i + 1] - first[i]);
  d.staged.pool_info[3] = float(n);
  const std::span<const FigureLight> all = std::span(throwing).first(n);
  const r::CameraMatrices camera =
      r::camera_matrices(view, d.mask ? double(d.mask.GetWidth()) / d.mask.GetHeight() : 1);
  const FigureView seen{d.mask ? camera.planes : nullptr, view.eye};
  const std::span<uint32_t> words(d.figure_words);
  const FigureCells cells = mark_figure_cells(all, seen, words.first<kFigureCellWords>());
  for (size_t i = 0; i < n; ++i)
    mark_figure_ways(all[i], seen,
                     words.subspan(kFigureCellWords + i * kWayWords).first<kWayWords>());
  // Whose light may come bent through a pool's surface: a bit a light.
  uint32_t in_water = 0, by_water = 0;
  for (size_t i = 0; i < size_t(d.staged.pool_info[0]); ++i) {
    const float *plan = d.staged.pools[i * 2], level = d.staged.pools[i * 2 + 1][0];
    for (size_t k = 0; k < n; ++k) {
      const std::array<float, 3>& p = all[k].at;
      const bool in =
          p[1] < level && p[0] >= plan[0] && p[0] <= plan[2] && p[2] >= plan[1] && p[2] <= plan[3];
      in_water |= uint32_t(in) << k;
      by_water |= uint32_t(reaches_pool(all[k], plan, level)) << k;
    }
  }
  d.figures_dry = by_water == 0;  // a light in a pool reaches it
  set4(d.staged.figure_corner, cells.corner[0], cells.corner[1], cells.corner[2], in_water);
  set4(d.staged.figure_per_m, cells.per_m[0], cells.per_m[1], cells.per_m[2], by_water);
  if (n > 0)
    device.queue.WriteBuffer(d.grid, uint64_t{kFigureWordsAt} * sizeof(uint32_t), words.data(),
                             (kFigureCellWords + n * kWayWords) * sizeof(uint32_t));
}

void prepare_bsp(gpu::Device& device, BspDraw& d, const r::FrameView& view, const Options& o) {
  const Scene& s = *d.scene;
  d.options = o;
  // r_virtual_textures: the pages the last frames read, streamed in before this one draws.
  if (d.pages) {
    // At most kPagesInFlight frames on the GPU: a loop no swap chain paces (a lab, headless)
    // would else queue frames faster than they draw, and their feedback would never come back.
    d.page_gate.wait(device, kPagesInFlight);
    d.pages->update(device, kAtlasUploads);
  }
  d.options.shadowed = std::clamp(o.shadowed, 0, d.cube_slots);
  const bool lights = o.mode == Mode::v2 && o.lighting == Lighting::lights;
  // The figures' shadows on the lightmaps (Options::lightmap_shadows): the map's own lights picked
  // for their cubes alone; the pools', the teleporters' and the moment's lights stay off.
  const bool overlay = lightmap_overlay(o);
  const bool picked = lights || overlay;
  // The lights offered: the map's own first (light_pick.hpp's reach lists follow their order),
  // then the pools', the teleporters' and the moment's.
  d.dynamic_points.clear();
  d.dynamic_cubes.assign(d.dynamic.size(), {-1.0f, 0.0f});
  d.lamp_points.clear();  // a thing carrying a light of the moment casts no shadow (mark_lamps)
  for (const DynamicLight& dl : d.dynamic)
    if (!dl.accent)
      for (const double c : dl.pos) d.lamp_points.push_back(static_cast<float>(c));
  mark_lamps(d.caster_boxes, d.lamp_points);
  if (lights || overlay) {
    // The pools' lights at the options' strengths, copied before any is offered.
    const auto scaled = [&d](const std::vector<PointLight>& from, double k,
                             const std::vector<float>& levels, std::vector<PointLight>& to) {
      to.clear();
      if (k <= 0) return;
      for (size_t i = 0; i < from.size(); ++i) {
        PointLight l = from[i];
        const double level = i < levels.size() ? double(levels[i]) : 1;
        for (double& c : l.colour) c *= k * level;
        if (l.model > 0 && size_t(l.model) < d.mover_rows.size()) {  // where its pool stands now
          const GpuMover& m = d.mover_rows[size_t(l.model)];
          if (m.range[2] != 0) continue;
          for (int c = 0; c < 3; ++c) l.pos[c] += double(m.offset[c]);
        }
        to.push_back(l);
      }
    };
    // By day as many times brighter as the eye is darker than by the rooms' light, as their
    // surfaces are drawn (bsp_sky.hpp's `own_light_gain`).
    const double own = o.own_light > 0 ? o.own_light : own_light_gain(view);
    scaled(d.lava, o.lava_lights ? o.lava_glow * own : 0, d.lava_levels, d.lava_points);
    scaled(d.slime, o.slime_glow * own, {}, d.slime_points);
    // The dynamic lights as point lights of the classic's brightness: the radius its reach.
    for (const DynamicLight& dl : d.dynamic) {
      PointLight l;
      for (int k = 0; k < 3; ++k) l.pos[k] = dl.pos[k];
      // A light entity of this value reaches the radius; its colour scaled so that half way out
      // it gives half its middle's light, as the classic's straight fall-off does.
      l.value = std::max(dl.radius, 0.01) / kUnitM;
      l.reach = dl.radius / 1.5;
      for (int k = 0; k < 3; ++k)
        l.colour[k] = 0.5 * dl.colour[k] * 256 / l.value * dl.strength(o.dynamic_strength);
      l.spot = dl.aimed;
      std::copy_n(dl.dir, 3, l.dir);
      std::copy_n(dl.cone_cos, 2, l.cone_cos);
      d.dynamic_points.push_back(l);
    }
  }
  std::vector<LightOffer>& offers = d.offers;
  offers.clear();
  if (picked) {
    // Over the lightmaps the map's lights are offered for their shadows alone: under the real
    // sources (Options::light_sources) a fill light, its source nowhere to be seen, throws none.
    const bool sources_only = overlay && o.light_sources > 0;
    for (const PointLight& l : s.lights)
      if (!sources_only || l.seen) offers.push_back({&l, false});
  }
  if (overlay && o.moving_casters > 0) {
    // Over the lightmaps every dynamic light (a flash, a blast, a fireball) is offered for a cube
    // of the walls alone, the nearest `moving_casters` taking one: the map throws its shadows from
    // it. The rest light through the walls, as the classic's did.
    for (size_t i = 0; i < d.dynamic_points.size(); ++i)
      offers.push_back({&d.dynamic_points[i], true, true});
  }
  if (lights) {
    for (const PointLight& l : d.lava_points) offers.push_back({&l, false});
    for (const PointLight& l : d.slime_points) offers.push_back({&l, false});
    if (o.portal_lights) {
      for (const PointLight& l : d.portals) offers.push_back({&l, false});
    }
    for (size_t i = 0; i < d.dynamic_points.size(); ++i)
      offers.push_back({&d.dynamic_points[i], true, d.dynamic[i].casts});
  }
  PickRules rules;
  rules.most = o.most;
  rules.shadowed = d.options.shadowed;
  rules.moving = std::max(o.moving_casters, 0);
  rules.overlay = overlay;
  rules.overlay_most = std::clamp(o.overlay_lights, 1, kMaxFrameLights);
  rules.bonfires = o.bonfires;
  rules.widest = kWidestAspect;
  LightChoice& choice = d.choice;
  if (picked) {
    GE_ZONE("bsp.pick");
    choose_lights(s.map, offers, &d.reach, view, rules, choice);
  } else {
    choice.drawn.clear();
    choice.casters.clear();
  }
  d.frame_lights.clear();
  d.frame_steady.clear();
  d.frame_fade.clear();
  // The fires' lights swell and dim with their flames' puffs (bsp_flames.hpp's fire_flicker).
  FireLook look;
  look.bonfires = o.bonfires;
  look.pace = o.fire_pace;
  d.frame_jobs.assign(size_t(kMaxShadowed) * 6 + kOrthos + size_t(kCasterLights) * 6 + 1, GpuJob{});
  // The cube slots (light_pick.hpp's deal_cubes): each caster keeps the slot that already holds
  // its cube; the rest take the slot left unused longest, at most `fresh_cubes` a frame, and fade
  // in from dark as their cube arrives: a light waiting for its cube lights nothing, never through
  // the walls. The map's first frame that shadows draws every cube whole: it is the load's, not
  // play's (unless the caller warms the map up over frames of its own: `first_all` off).
  d.slots.slots = d.cube_slots;
  const bool any_held = std::any_of(d.slots.held.begin(), d.slots.held.begin() + d.cube_slots,
                                    [](bool held) { return held; });
  const size_t budget = fresh_cube_budget(o, any_held, d.cube_slots);
  std::vector<std::array<float, 4>>& keys = d.caster_keys;
  keys.clear();
  std::vector<uint8_t>& moving = d.caster_moving;
  moving.clear();
  for (const size_t c : choice.casters) {
    moving.push_back(choice.drawn[c].dynamic ? 1 : 0);
    double sphere[4];
    light_sphere(*choice.drawn[c].light, o.bonfires, sphere);
    keys.push_back({float(sphere[0]), float(sphere[1]), float(sphere[2]), float(sphere[3])});
  }
  // The time since the last frame (a still clock, a lab's, counts a frame at 60 Hz).
  const double dt = view.time_s > d.last_time_s && view.time_s - d.last_time_s < 0.25
                        ? view.time_s - d.last_time_s
                        : 1.0 / 60;
  d.last_time_s = view.time_s;
  deal_cubes(d.slots, keys, budget, dt, o.light_fade_s, d.deal, moving);
  d.fresh_slots = d.deal.fresh;
  d.cube_draws.clear();
  d.cube_first.resize(d.fresh_slots.size());
  for (size_t k = 0; k < d.fresh_slots.size(); ++k)
    cube_runs(d.shadow_faces, d.slots.key[size_t(d.fresh_slots[k])].data(), d.cube_draws,
              d.cube_first[k].data());
  d.shadows_waiting = d.deal.waiting;
  // Each drawn light's caster row (-1: not a caster).
  std::vector<int>& row_of = d.caster_row;
  row_of.assign(choice.drawn.size(), -1);
  for (size_t k = 0; k < choice.casters.size(); ++k) row_of[choice.casters[k]] = int(k);
  // The casters with their cube, by priority, as indices into frame_lights.
  std::vector<size_t>& casters = d.frame_casters;
  casters.clear();
  for (size_t at = 0; at < choice.drawn.size(); ++at) {
    const LightOffer& offer = choice.drawn[at];
    const PointLight& l = *offer.light;
    const int row = row_of[at];
    const int slot = row >= 0 ? d.deal.slot[size_t(row)] : -1;
    const double fade = row >= 0 ? d.deal.fade[size_t(row)] : 1.0;
    if (overlay && offer.dynamic) {
      // A dynamic light over the lightmaps: not one of the overlay's lights (the lightmaps never
      // held its light), only its cube, read by the dynamic lights' own path (below).
      const size_t i = size_t(offer.light - d.dynamic_points.data());
      if (slot >= 0 && fade > 0 && i < d.dynamic_cubes.size()) {
        double sphere[4];
        light_sphere(*offer.light, o.bonfires, sphere);
        d.dynamic_cubes[i] = {float(slot * 6), float(sphere[3])};
      }
      continue;
    }
    if (fade <= 0) continue;  // waiting for its cube: dark this frame
    GpuLight g{};
    double near = 0;  // m: what its light is softened over near it (`near_soft`)
    double sphere[4];
    light_sphere(l, o.bonfires, sphere);
    if (l.physical) {
      set4(g.colour, l.colour[0] * l.value, l.colour[1] * l.value, l.colour[2] * l.value, 1);
    } else {
      // The classic's light at half its reach, value / 2 of 128, matched by an inverse square:
      // the strength a metre off is that times the half reach squared.
      const double half = l.value * kUnitM / 2;
      const double at1 =
          l.value / 256.0 * half * half * l.gain * o.strength *
          (o.flicker || l.flicker != Flicker::candle ? fire_flicker(l, view.time_s, look)
                                                     : kFireFlickerMean) *
          fire_light_gain(l, o.bonfires) * fade;
      set4(g.colour, l.colour[0] * at1, l.colour[1] * at1, l.colour[2] * at1, 0);
      near = o.near_soft * half;
    }
    set4(g.pos, sphere[0], sphere[1], sphere[2], sphere[3]);
    // A fire lights the wall behind it from its whole flame: its light softened over its height.
    const double soft = std::max(fire_light_size(l, o.bonfires), l.soft_m);
    const double spread = std::max(soft, near);
    // An aimed light: full inside info.w's cosine, none outside spot.w's; x its cube's first face
    // (-1: none).
    set4(g.info, slot >= 0 ? slot * 6 : -1, spread * spread, 0, l.spot ? l.cone_cos[0] : -1);
    // Whether it throws a figure's shadow (Options::fill_shadows): a source he can see.
    // Over the lightmaps every picked light throws one: a map lit by its lightmaps (Quake II's)
    // names few of its lights' sources.
    // Under the real sources (Options::light_sources) only a light at a source he can see does.
    const bool figure = o.light_sources > 0
                            ? offer.dynamic || (l.seen && !l.physical)
                            : o.fill_shadows || overlay || offer.dynamic || (l.seen && !l.physical);
    // Its shadows as soft as its source is big: a flame's over its size, a bulb's sharp; z 1 when
    // it throws a figure's.
    // A fill light over the lightmaps, its source nowhere to be seen: soft, as light from round
    // the room is (kUnseenSourceM).
    double source = overlay && !l.seen && !offer.dynamic ? kUnseenSourceM : kPointSourceM;
    if (o.light_sources > 0 && !offer.dynamic && l.source == LightSource::sky) source = kSkySourceM;
    if (o.light_sources > 0 && !offer.dynamic && l.source == LightSource::liquid)
      source = kPoolSourceM;
    set4(g.more, -1, std::max(soft * kFlameWidthShare, source), figure ? 1 : 0, 0);
    if (l.spot)
      set4(g.spot, l.dir[0], l.dir[1], l.dir[2], l.cone_cos[1]);
    else
      set4(g.spot, 0, -1, 0, -2);
    if (slot >= 0) casters.push_back(d.frame_lights.size());
    d.frame_lights.push_back(g);
    d.frame_steady.push_back(offer.dynamic ? 0 : 1);
    d.frame_fade.push_back(float(fade));
  }
  // Every held slot's six faces, so the jobs buffer always says what its cubes hold.
  for (int k = 0; k < d.cube_slots; ++k) {
    if (!d.slots.held[size_t(k)]) continue;
    for (int f = 0; f < 6; ++f)
      d.frame_jobs[size_t(k) * 6 + size_t(f)] = cube_face_job(d.slots.key[size_t(k)].data(), f);
  }
  const int shadowed = int(casters.size());
  d.shadowed = shadowed;
  // The moving casters as capsules: the nearest the eye, each its box's vertical capsule.
  {
    const std::vector<Capsule> caps =
        lights && o.capsules ? shadow_capsules(d.caster_boxes, view.eye) : std::vector<Capsule>{};
    // w: the share of the bounce a figure's shadow dims (Options::fill_shadows; bsp.wgsl).
    set4(d.staged.capsule_info, double(caps.size()), o.soft_casters ? 0 : 1,
         std::clamp(o.view_shadows, 0, 2), o.fill_shadows ? kIndirectShadow : 0);
    for (size_t c = 0; c < caps.size(); ++c) {
      set4(d.staged.capsules[c * 2], caps[c].a[0], caps[c].a[1], caps[c].a[2], caps[c].r);
      set4(d.staged.capsules[c * 2 + 1], caps[c].b[0], caps[c].b[1], caps[c].b[2], 0);
    }
  }
  // The pools the lights shine through (bsp.wgsl's across_pools).
  {
    const size_t n = std::min(o.pools.size(), size_t(kShadowPools));
    set4(d.staged.pool_info, double(n), 0, 0, 0);
    for (size_t i = 0; i < n; ++i) {
      const Options::Pool& w = o.pools[i];
      set4(d.staged.pools[i * 2], w.box[0], w.box[1], w.box[2], w.box[3]);
      set4(d.staged.pools[i * 2 + 1], w.level, w.extinction, w.chop, 0);
    }
  }
  // The classic's and v2's lightmaps: the dynamic lights added; one with a cube casts figures too.
  const size_t dynamic_first = d.frame_lights.size();
  d.staged.pool_info[1] = float(dynamic_first);
  if (!lights) {
    for (size_t i = 0; i < d.dynamic.size() && i < size_t(kMaxDynamic); ++i) {
      const DynamicLight& dl = d.dynamic[i];
      GpuLight g{};
      set4(g.pos, dl.pos[0], dl.pos[1], dl.pos[2], std::max(dl.radius, 0.01));
      const double k = dl.strength(o.dynamic_strength);
      set4(g.colour, dl.colour[0] * k, dl.colour[1] * k, dl.colour[2] * k, 0);
      // x: its cube's first layer (-1 none), y: the cube's far, m.
      // w: 1 a share of the wall's own light; under 0 an aimed one's full-light cosine, negated.
      set4(g.info, d.dynamic_cubes[i][0], d.dynamic_cubes[i][1], 1,
           dl.aimed     ? -dl.cone_cos[0]
           : dl.of_wall ? 1
                        : 0);
      if (dl.aimed)
        set4(g.spot, dl.dir[0], dl.dir[1], dl.dir[2], dl.cone_cos[1]);
      else
        set4(g.spot, 0, -1, 0, -2);
      // One with a cube of the walls (`moving_casters` of them, the nearest) throws the figures'
      // shadows too (a flash, a blast, a shot going by). One without lights through the walls as
      // the classic's did, so it throws none: a figure's shadow from it would fall where the bars
      // and walls between cast none, the world lit through itself and only the figure dark.
      const bool walls = d.dynamic_cubes[i][0] >= 0;
      set4(g.more, -1, kPointSourceM, walls ? 1 : 0, 0);
      d.frame_lights.push_back(g);
      d.frame_steady.push_back(0);
      d.frame_fade.push_back(1);
    }
  }
  for (const GpuLight& g : d.frame_lights)
    for (size_t i = 0; i < size_t(d.staged.pool_info[0]); ++i) {
      const float *box = d.staged.pools[i * 2], *p = g.pos;
      if (p[1] < d.staged.pools[i * 2 + 1][0] && p[0] >= box[0] && p[0] <= box[2] &&
          p[2] >= box[1] && p[2] <= box[3])
        d.staged.pool_info[2] = 1;
    }
  // Options::lightmap_saturation: the lights toward a grey of their brightest channel as well (the
  // walls' sum of light is made so in the shader; the figures read these colours as they are).
  if (const auto keep = float(std::clamp(o.lightmap_saturation, 0.0, 1.0)); keep < 1)
    for (GpuLight& g : d.frame_lights) {
      const float y = std::max({g.colour[0], g.colour[1], g.colour[2]});
      for (int k = 0; k < 3; ++k) g.colour[k] = y + keep * (g.colour[k] - y);
    }
  // The moving casters: the shadowed lights that light one of them most, each a cube of them
  // this frame (the options' count of them at most).
  d.caster_lights = 0;
  d.caster_count = 0;
  for (auto& c : d.staged.caster_cones) c[3] = 2;  // a row with no cube: no way inside
  d.caster_runs.clear();
  const int cast_by = std::clamp(o.caster_lights, 0, kCasterLights);
  const bool casting = picked && !d.casters.empty() && cast_by > 0;
  if (casting) {
    d.caster_count = uint32_t(std::min<size_t>(d.casters.size() / 3, kMaxCasterVerts) / 3 * 3);
    bool runs_known = true;
    for (const CasterBox& b : d.caster_boxes) runs_known = runs_known && b.count > 0;
    // Only the lights that throw a figure's shadow get a cube of the casters, the moment's first.
    // Each faded in and out over kCasterFadeS (casters.hpp's hold_casters); the map's first frame
    // that shadows (no cube held yet) has them whole at once, as its cubes are.
    const std::vector<size_t> ranked = caster_order(
        d.frame_lights, casters, dynamic_first, d.caster_boxes, view.eye, size_t(cast_by + 1) / 2);
    const double step = any_held ? dt / kCasterFadeS : 1.0;
    for (const HeldCaster& h :
         hold_casters(d.caster_held, d.frame_lights, d.frame_steady, ranked, cast_by, step)) {
      if (d.caster_lights >= cast_by) break;
      const size_t c = h.light;
      GpuLight& g = d.frame_lights[c];
      const int n = d.caster_lights++;
      g.more[0] = float(n);
      // z: the share of its figures' shadows shown (bsp.wgsl's shadow_across). Over the
      // lightmaps a map's light hides what its lightmap holds, never its faded colour, so its
      // cube's fade counts here too.
      const float cube_fade = overlay && g.colour[3] < 0.5f ? d.frame_fade[c] : 1.0f;
      g.more[2] = h.weight * cube_fade;
      const CasterCones cones = caster_cones(g, d.caster_boxes, kSearchWiden);
      g.more[3] = cones.nearest;
      for (int k = 0; k < kCasterCones; ++k)
        for (int a = 0; a < 4; ++a)
          d.staged.caster_cones[n * kCasterCones + k][a] = cones.cone[k][a];
      // Each face draws only the casters that reach it (all of them when a box's run is unknown).
      for (int f = 0; f < 6; ++f) {
        d.caster_face_first[n * 6 + f] = uint32_t(d.caster_runs.size());
        if (!runs_known) {
          d.caster_runs.insert(d.caster_runs.end(), {0, d.caster_count});
          continue;
        }
        for (const CasterBox& b : d.caster_boxes) {
          const uint32_t end = std::min(b.first + b.count, d.caster_count);
          if (b.first >= end || b.lamp || !box_in_face(b, g.pos, g.pos[3], f) ||
              box_holds(b, g.pos))
            continue;
          // A run that follows the last one joins it.
          const size_t r = d.caster_runs.size();
          if (r > d.caster_face_first[n * 6 + f] &&
              d.caster_runs[r - 2] + d.caster_runs[r - 1] == b.first) {
            d.caster_runs[r - 1] = end - d.caster_runs[r - 2];
          } else {
            d.caster_runs.insert(d.caster_runs.end(), {b.first, end - b.first});
          }
        }
      }
      d.caster_face_first[n * 6 + 6] = uint32_t(d.caster_runs.size());
      for (int f = 0; f < 6; ++f)  // turned as the world cube's (a moment's light may have none)
        d.frame_jobs[size_t(kMaxShadowed) * 6 + kOrthos + size_t(n) * 6 + size_t(f)] =
            cube_face_job(g.pos, f);
    }
  } else {
    d.caster_held.clear();
  }
  stage_figure_lights(device, d, view, dynamic_first);
  // The sun's map and the zenith's over the whole map.
  const double centre[3] = {(s.mins[0] + s.maxs[0]) / 2, (s.mins[1] + s.maxs[1]) / 2,
                            (s.mins[2] + s.maxs[2]) / 2};
  const double ext[3] = {s.maxs[0] - s.mins[0], s.maxs[1] - s.mins[1], s.maxs[2] - s.mins[2]};
  const double radius = 0.5 * std::sqrt(ext[0] * ext[0] + ext[1] * ext[1] + ext[2] * ext[2]) + 1;
  double sun[3];
  r::sun_direction(view, sun);
  const double toward[3] = {-sun[0], -sun[1], -sun[2]};
  const double down[3] = {0, -1, 0};
  d.staged.ortho[0] = ortho_job(toward, centre, radius, radius);
  // The moving casters along the sun, round the eye, the depth as deep as the map's.
  d.sun_caster = lights && casting && sun[1] > 0;
  d.staged.sun_caster = ortho_job(toward, view.eye, kSunCasterHalfM, 2 * radius);
  d.staged.sun_caster.info[2] = d.sun_caster ? 1.0f : 0.0f;
  d.frame_jobs.back() = d.staged.sun_caster;
  d.staged.ortho[1] = ortho_job(down, centre, radius, radius);
  for (uint32_t k = 0; k < kOrthos; ++k)
    d.frame_jobs[size_t(kMaxShadowed) * 6 + k] = d.staged.ortho[k];
  // r_raytrace: on, its rays a light, and the bodies they meet (the lamps left out).
  const int bodies = o.raytrace > 0 ? ray_bodies(d.caster_boxes, view.eye, d.staged.ray_bodies) : 0;
  set4(d.staged.glow, std::max(o.glow, 0.0), std::clamp(o.raytrace, 0, 3),
       std::clamp(o.raytrace_rays, 1, 16), bodies);
  // r_raytrace's shadows at half resolution (BspDraw::rays): the traced moving lights that cast,
  // a slot each in the order of the lights (bsp.wgsl's rays_light), and whether each slot holds
  // the light it held last frame where it stood (its history kept).
  {
    int slots = 0;
    float keep[kRaySlots] = {};
    if (o.raytrace > 0) {
      for (const GpuLight& g : d.frame_lights) {
        if (slots >= kRaySlots) break;
        if (g.info[2] < 0.5f || (g.info[0] < 0 && g.more[0] < 0) || g.colour[3] > 0.5f) continue;
        const auto& was = d.rays_at[size_t(slots)];
        const float dx = g.pos[0] - was[0], dy = g.pos[1] - was[1], dz = g.pos[2] - was[2];
        keep[slots] = d.rays_ran && slots < d.rays_were &&
                              dx * dx + dy * dy + dz * dz < kRaysStillM * kRaysStillM
                          ? 1.0f
                          : 0.0f;
        d.rays_at[size_t(slots)] = {g.pos[0], g.pos[1], g.pos[2]};
        ++slots;
      }
    }
    d.rays_now = slots > 0 && o.raytrace_half && world_look(d) == WorldLook::modern &&
                 d.rays_group && d.p_rays != gpu::PipelineSet::kNone;
    set4(d.staged.rays_keep[0], keep[0], keep[1], keep[2], slots);
    set4(d.staged.rays_keep[1], keep[3], keep[4], keep[5], d.rays_now ? 1 : 0);
    d.rays_were = slots;
    d.rays_ran = d.rays_now;
  }
  // r_raytrace 3: the moving lights' bounce off the walls they strike (world_rays.hpp).
  if (o.raytrace > 2 && d.ray_albedo.size() != d.ray_textures.size()) {
    const std::vector<std::array<float, 3>> means = texture_means(s);
    d.ray_albedo.assign(d.ray_textures.size(), {0.35f, 0.35f, 0.35f});
    for (size_t i = 0; i < d.ray_textures.size(); ++i)
      if (d.ray_textures[i] < means.size()) d.ray_albedo[i] = means[d.ray_textures[i]];
  }
  const int bounced = o.raytrace > 2 ? bounce_points(d.ray_world, d.dynamic, o.dynamic_strength,
                                                     d.staged.bounce, d.ray_albedo)
                                     : 0;
  // y: the map's own light is coloured in its lightmaps (a 46 map's are), so the rebake lends it
  // only its direction, never its colour (bsp.wgsl's `rebaked`).
  // w: the sky in real time over the rebaked light (Options::sky_sun), its share. At night the
  // moon keys, its light lifted as the sky seen through the faces is (Options::sky_seen), or a
  // moonlit opening would show nothing against the torch-lit halls.
  const bool sky_sun = o.mode == Mode::v2 && o.lighting == Lighting::rebaked && o.sky_sun > 0;
  const double night_lift = view.night.moon_key ? std::max(o.sky_seen, 1.0) : 1.0;
  set4(d.staged.bounce_info, bounced, s.map.family == ge::bsp::Family::v46 ? 1 : 0,
       s.rebake_gain ? 1 : 0, sky_sun ? o.sky_sun * o.sky_light * night_lift : 0);
  // The orthographic maps this frame reads (the sun's and the zenith's lit in real time, the sun's
  // for its fog), drawn only when their camera moved.
  {
    const bool v2_lights = o.mode == Mode::v2 && o.lighting == Lighting::lights;
    const bool fog_sun = o.mode == Mode::v2 && o.fog_sun;
    const bool need[kOrthos] = {v2_lights || fog_sun || sky_sun, v2_lights || sky_sun};
    for (uint32_t k = 0; k < kOrthos; ++k) {
      const bool same = d.ortho_held[k] && same_job(d.ortho_drawn[k], d.staged.ortho[k]);
      d.ortho_fresh[k] = need[k] && !same;
      if (d.ortho_fresh[k]) {
        d.ortho_drawn[k] = d.staged.ortho[k];
        d.ortho_held[k] = true;
      }
    }
  }

  set4(d.staged.info, o.mode == Mode::v2 ? 1 : 0,
       o.lighting == Lighting::lights    ? 1
       : o.lighting == Lighting::rebaked ? 2
                                         : 0,
       double(d.frame_lights.size()), o.ambient);
  set4(d.staged.info2, view.time_s, kCubeSize, kOrthoSize, o.brightness);
  // The bounce's share; negative: the rebake's bounce in its place (this share where it has none).
  const bool rebounce = o.rebake_bounce && o.mode == Mode::v2 && !s.rebaked.bounce.empty();
  const double share = o.lighting == Lighting::lights ? o.bounce : 0;
  const bool filter = o.mode == Mode::v2 ? !o.crisp : o.classic_filtered;
  set4(d.staged.info3, o.minlight, rebounce && share > 0 ? -share : share, o.sky_light,
       filter ? 1 : 0);
  // The relief (v2, a scene with a surface atlas): on, the parallax's depth and reach.
  const bool relief = o.relief && o.mode == Mode::v2 && !s.surface.levels.empty();
  const double parallax = relief ? std::max(o.parallax, 0.0) : 0;
  // The map's sky box: on, and half a texel of a face (its edges are inset by it).
  const bool box = !s.sky_box.levels.empty() && s.sky_box_face > 0;
  const double inset = box ? 0.5 / double(s.sky_box_face) : 0;
  // Which of its colours the software look reads, and whether the sky stands behind all else.
  const bool soft = o.software && o.mode == Mode::classic && soft_scene(s);
  const int sky_bits =
      (box && soft && s.sky_box_flat ? 1 : 0) + (o.sky_behind && o.cull && o.pvs ? 2 : 0);
  // w: how strongly a face reflects the room (r_reflections; v2 only).
  set4(d.staged.sky_box, box ? 1 : 0, inset, sky_bits, o.mode == Mode::v2 ? o.reflections : 0);
  // Its turn by the level's clock (the map's skyaxis and skyrotate); the third row's w 1 draws
  // the teleporters' faces as their warped pictures (Options::teleport_field off), 2 their field
  // lit by the room (Options::teleport_lit), 0 lit full, 3 the view through one
  // (Options::teleport_view).
  double turn[3][3];
  // The software renderer never turned its sky.
  sky_box_turn(s.sky_axis, soft ? 0 : s.sky_rotate, view.time_s, turn);
  for (int r = 0; r < 3; ++r)
    set4(d.staged.sky_turn[r], turn[r][0], turn[r][1], turn[r][2],
         r == 0   ? (o.wave_clock >= 0 ? o.wave_clock : view.time_s)
         : r == 1 ? d.warp_reach
                  : (o.teleport_view && o.mode == Mode::v2 && d.tele_group ? 3
                     : !o.teleport_field                                   ? 1
                     : o.teleport_lit                                      ? 2
                                                                           : 0));
  // How opaque each liquid is (the see-through pass reads it).
  set4(d.staged.liquid_alpha, o.liquid_alpha[0], o.liquid_alpha[1], o.liquid_alpha[2],
       o.liquid_alpha[3]);
  // The flat colours, linear (the shader multiplies them as it does a texel).
  const auto lin = [](double c) { return srgb_decode(std::clamp(c, 0.0, 1.0)); };
  set4(d.staged.flat_wall, lin(o.wall_colour[0]), lin(o.wall_colour[1]), lin(o.wall_colour[2]),
       o.flat_walls ? 1 : 0);
  set4(d.staged.flat_floor, lin(o.floor_colour[0]), lin(o.floor_colour[1]), lin(o.floor_colour[2]),
       o.flat_floors ? 1 : 0);
  set4(d.staged.fast_sky, lin(o.sky_colour[0]), lin(o.sky_colour[1]), lin(o.sky_colour[2]),
       o.fast_sky ? 1 : (o.sky_played ? (o.cull && o.pvs ? -2 : -1) : 0));
  // w: 1 the figures' shadows over the lightmaps by the picked lights.
  set4(d.staged.detail, std::max(o.picmip, 0), o.unlit > 0 ? 2 : (o.fullbright ? 1 : 0),
       o.from_above ? 1 : 0, lightmap_overlay(o) && d.caster_lights > 0 ? 1 : 0);
  set4(d.staged.classic, o.classic_light, o.classic_lift, std::clamp(o.anisotropy, 1, 16),
       o.crisp_sky ? 1 : 0);
  const std::vector<DarkLight> dark = o.mode == Mode::v2 && o.unlit <= 0 && !o.fullbright
                                          ? nearest_dark(d.dark, view.eye)
                                          : std::vector<DarkLight>{};
  set4(d.staged.after, o.motion_read ? 1 : 0, double(dark.size()), 0, 0);
  for (size_t i = 0; i < dark.size(); ++i) {
    const DarkLight& l = dark[i];
    set4(d.staged.dark[i * 2], l.pos[0], l.pos[1], l.pos[2], l.radius);
    set4(d.staged.dark[i * 2 + 1], l.takes[0], l.takes[1], l.takes[2],
         l.fall == DarkFall::pool ? 1 : 0);
  }
  const bool face_mips = soft && o.software_view[0] > 0 && o.software_view[1] > 0;
  set4(d.staged.soft, soft ? 1 : 0, std::max(o.software_step, 0), o.software_brightest ? 1 : 0,
       face_mips ? 1 : 0);
  // The GL look's rules, the classic mode's alone (the software look's are its own).
  const bool gl = o.mode == Mode::classic && !soft;
  set4(d.staged.gl, gl ? std::max(o.gl_gamma, 0.01) : 1, gl ? std::max(o.gl_light_gain, 0.0) : 1,
       gl ? std::max(o.gl_light_cap, 0.0) : 0,
       (gl && !o.gl_glow ? 1 : 0) + (gl && o.gl_mip_nearest ? 2 : 0) +
           (gl && o.gl_mip_nearest && d.boxed ? 4 : 0) + (gl && d.warp_grid ? 8 : 0) +
           (gl && d.box_stretched ? 16 : 0));
  set4(d.staged.faces, o.face_alpha && (o.mode == Mode::classic || o.mode == Mode::v2) ? 1 : 0,
       gl && o.gl_intensity > 1 ? o.gl_intensity : 0, display_blend(d) ? 1 : 0,
       o.painted_light && o.mode == Mode::v2
           ? std::max(o.painted_gain, 0.01) * (o.software_brightest ? -1 : 1)
           : 0);
  set4(d.staged.paint, std::clamp(o.saturation, 0.0, 1.0), o.invert ? 1 : 0,
       std::clamp(o.lightmap_saturation, 0.0, 1.0), std::clamp(o.dlight_falloff, 0, 2));
  set4(d.staged.info4, o.bump, o.pack_sky ? 1 : 0, parallax > 0 ? o.parallax_reach : 0,
       relief ? o.specular : 0);
  set4(d.staged.info5, 1.0 / double(s.light_layers), s.light_layers,
       relief ? std::max(o.relief_strength, 1e-3) : 0, parallax);
  // Every lit frame's, and the modern look's with lights of the moment's: a room of glowing things
  // has thirty of them, each reaching a few faces.
  if (lights || (o.mode == Mode::v2 && d.frame_lights.size() > dynamic_first)) {
    GE_ZONE("bsp.grid");
    d.grid_refs = bin_light_grid(d.frame_lights, view.eye, d.grid_rows, d.staged.grid);
  } else {
    d.grid_refs = 0;
    set4(d.staged.grid, 0, 0, 0, 0);
  }
  bool liquids_shown = false;  // whether a see-through liquid may be in the view
  for (Kind k : {kWarp, kTele, kWater, kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall})
    liquids_shown = liquids_shown || ((see_through_liquids(o) >> k & 1u) != 0 && d.range[k][1] > 0);
  bool by_sight = o.cull && o.pvs;  // whether the frame's set is the map's visibility
  if (o.cull) {
    GE_ZONE("bsp.cull");
    // The modern water drawn by its own pass is see-through too: the set sees on into it.
    const bool own_water = o.mode == Mode::v2 && !o.warped_water;
    // What can light a face beside the light it carries (FaceClass): the moment's lights standing
    // over the lightmaps, and the sky in real time.
    std::array<std::array<float, 4>, kMaxDynamic> moment;
    size_t moments = 0;
    for (size_t i = dynamic_first; i < d.frame_lights.size() && moments < moment.size(); ++i) {
      const GpuLight& g = d.frame_lights[i];
      moment[moments++] = {g.pos[0], g.pos[1], g.pos[2], g.pos[3]};
    }
    const CullAsks asks{.facing_only = o.cull_facing_only,
                        .no_frustum = o.no_frustum,
                        .no_world = o.no_world,
                        .moment = std::span(moment).first(world_classed(d) ? moments : 0),
                        .sky = world_classed(d) && d.staged.bounce_info[3] > 0};
    const double aspect = d.mask ? double(d.mask.GetWidth()) / d.mask.GetHeight() : 0;
    const r::CameraMatrices camera = r::camera_matrices(view, aspect > 0 ? aspect : 1);
    const auto may_show = [&](uint32_t kinds) {
      return aspect <= 0 || o.no_frustum ||
             kinds_may_show(d.cull, s, kinds, camera.planes, view.eye);
    };
    prepare_bsp_cull(device, d.cull, s, view.eye, o.pvs, d.areas, own_water, asks);
    // The visibility of a map before 46 was often worked out with its liquids solid: with one seen
    // through in view, what lies past it may be missing from the set, so every face is drawn.
    // A teleporter drawn as water is seen through too, though none of it is drawn here.
    const uint32_t liquids = see_through_liquids(o);
    const uint32_t through = liquids | (o.teleport_water && o.mode == Mode::v2 ? 1u << kTele : 0u);
    if (o.pvs && s.map.family != Family::v46 && through != 0 && may_show(through)) {
      by_sight = false;
      prepare_bsp_cull(device, d.cull, s, view.eye, false, d.areas, own_water, asks);
    }
    d.sky_shown = may_show(1u << kSky);
    liquids_shown = liquids_shown && may_show(liquids);
    d.over_shown = liquids_shown || may_show(kGlassKinds);
  } else {
    d.sky_shown = d.over_shown = true;
  }
  {
    GE_ZONE("bsp.over_layers");
    over_layers(d, s, view, by_sight, liquids_shown);
    for (size_t i = 0; i < d.over_boxes.size() && d.runs_boxes; ++i)
      device.queue.WriteBuffer(d.runs_boxes, (i + 1) * kRunsBox, d.over_boxes[i].data(),
                               sizeof d.over_boxes[i]);
  }
  if (face_mips) {
    // After the cull: a world face outside the potentially visible set is never drawn.
    GE_ZONE("bsp.soft_mips");
    const auto [lo, hi] = soft_face_mips(
        d, view, o, o.cull ? std::span<const uint8_t>(d.cull.seen) : std::span<const uint8_t>{});
    if (lo < hi)
      device.queue.WriteBuffer(d.soft_mips, uint64_t(lo) * 4, d.soft_mip_words.data() + lo,
                               size_t(hi - lo) * 4);
  }
  for (int k = 0; k < kLightStyles; ++k)
    d.staged.styles[k] =
        float(o.lerp_styles ? style_level_lerped(d.light_styles[size_t(k)], view.time_s)
              : o.flicker && o.mode == Mode::v2
                  ? style_level_glided(d.light_styles[size_t(k)], view.time_s)
                  : style_level(d.light_styles[size_t(k)], view.time_s));
  const double veil = o.sky_light * o.sky_seen;
  set4(d.staged.veil, veil * o.sky_tint[0], veil * o.sky_tint[1], veil * o.sky_tint[2],
       o.unlit > 0 ? o.unlit : s.full_light);
  if (s.sky_texture < s.map.textures.size()) {
    // The sky texture's rectangle: any vertex of a sky face carries it.
    if (!d.sky_rect_found) {  // asked once: a map may have no such face, or its last ones
      d.sky_rect_found = true;
      const auto v = std::ranges::find_if(s.vertices, [](const auto& q) { return q.kind == kSky; });
      if (v != s.vertices.end()) std::memcpy(d.staged.sky, v->rect, sizeof d.staged.sky);
    }
  }
  GE_ZONE("bsp.upload");
  device.queue.WriteBuffer(d.uniform, 0, &d.staged, sizeof d.staged);
  if (!d.frame_lights.empty()) {
    device.queue.WriteBuffer(d.lights, 0, d.frame_lights.data(),
                             d.frame_lights.size() * sizeof(GpuLight));
  }
  if (d.staged.grid[3] > 0) {
    device.queue.WriteBuffer(d.grid, 0, d.grid_rows.data(),
                             (size_t(kGridCells) + 1 + d.grid_refs) * sizeof(uint32_t));
  }
  device.queue.WriteBuffer(d.jobs, 0, d.frame_jobs.data(), d.frame_jobs.size() * sizeof(GpuJob));
  if (d.caster_lights > 0 || d.sun_caster)  // the sun's tile draws them too
    device.queue.WriteBuffer(d.caster_vertices, 0, d.casters.data(),
                             size_t(d.caster_count) * 3 * sizeof(float));
  if (d.movers_dirty) {
    device.queue.WriteBuffer(d.movers, 0, d.mover_rows.data(),
                             d.mover_rows.size() * sizeof(GpuMover));
    d.movers_dirty = false;
  }
}

}  // namespace ge::bsp::app
