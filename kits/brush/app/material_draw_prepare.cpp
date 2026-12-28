// A 46 map drawn by its materials (material_draw.hpp): a frame prepared, pass by pass (the
// view's eye, what is in sight, the meshes and the lights' passes staged, run by run), a portal's
// view and a video frame shown.
//
// ge:summary Draws a material scene on the GPU: a frame prepared, pass by pass, a stage a draw
// ge:keywords material draw prepare_material_draw stage-pass portal mirror lights-pass
// ge:keywords video-frame sight far-plane sun moon clouds_away
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_draw.hpp"

#include "brush/app/material_draw_internal.hpp"
#include "brush/app/material_surface.hpp"

namespace ge::brush::app {

using namespace detail::material_draw;

namespace detail::material_draw {

// The sky scene's view among MaterialDraw::frames.
constexpr uint32_t kSceneFrame = 2;

// One view of a frame: the eye it is drawn from, what of the map is kept, whether a mirror
// turned it round, and which of the draw's frame blocks it reads.
struct Pass {
  SceneEye eye;
  float keep[4] = {0, 0, 0, -1};
  bool mirrored = false;
  uint32_t frame = 0;                // MaterialDraw::frames
  ViewFog fog;                       // the distance fogs it is drawn in (none over another frame)
  std::span<const uint8_t> seen;     // the surfaces in sight; empty: every one
  float sight_from[3] = {};          // where the map's visibility is read from
  std::span<const uint8_t> areas;    // the areas shown
  std::span<const uint32_t> leaves;  // MaterialDraw::MapSight's, beside `seen`
  // The portal (MaterialScene::portals) the view is through, or the frame's own looks through.
  int32_t through = -1;
  bool meshes_only = false;  // what a pane mirrors (MaterialView::mirror_clip)
};

// The planes a view's picture lies within: its four edges through the eye, half a unit out,
// and for a portal's view the plane nothing behind is drawn.
SceneSight sight_of(const Pass& pass, const MaterialView& view) {
  SceneSight sight;
  sight.seen = pass.seen;
  sight.no_patches = view.no_curves;
  if (view.no_cull) {
    if (pass.frame != 0) std::copy_n(pass.keep, 4, sight.planes[sight.plane_count++]);
    return sight;
  }
  const float* side[2] = {pass.eye.left, pass.eye.up};
  for (int edge = 0; edge < 4; ++edge) {
    const float half = edge_lean(edge, view.fov_x, view.fov_y, view.shift_y);
    const float lean = std::sin(half);
    const float out = std::cos(half) * (edge % 2 == 0 ? 1.0f : -1.0f);
    float* plane = sight.planes[sight.plane_count++];
    plane[3] = -0.5f;
    for (int k = 0; k < 3; ++k) {
      plane[k] = pass.eye.ahead[k] * lean + side[edge / 2][k] * out;
      plane[3] += plane[k] * pass.eye.at[k];
    }
  }
  if (pass.frame != 0) std::copy_n(pass.keep, 4, sight.planes[sight.plane_count++]);
  return sight;
}

// The farthest corner of the world's box from `at` bounds a view's depth.
float far_from(const MaterialScene& scene, const float at[3]) {
  double far_sq = 0;
  for (int corner = 0; corner < 8; ++corner) {
    double sq = 0;
    for (int k = 0; k < 3; ++k) {
      const double edge = (corner >> k & 1) != 0 ? scene.maxs[k] : scene.mins[k];
      sq += (edge - at[k]) * (edge - at[k]);
    }
    far_sq = std::max(far_sq, sq);
  }
  return float(std::sqrt(far_sq)) + 64.0f;
}

// The view of the map's leaves a pass has (view_reach.hpp).
LeafView leaves_of(const Pass& pass, const MaterialView& view) {
  LeafView leaves;
  leaves.map = view.sight;
  leaves.leaf = leaf_at(*view.sight, pass.sight_from);
  leaves.areas = pass.areas;
  leaves.among = pass.leaves;
  leaves.whole = view.whole;
  std::copy_n(pass.eye.at, 3, leaves.eye);
  view_edges(pass.eye, view.fov_x, view.fov_y, leaves.edges, view.shift_y);
  return leaves;
}

// How far off a pass's clouds hang: by what it sees of the map, or with no map to ask by
// `far_units`. A map's visibility and the picture's edges switched off count for nothing here too.
float clouds_of(const Pass& pass, const MaterialView& view, float far_units) {
  if (view.sight == nullptr) return cloud_distance(far_units);
  LeafView leaves = leaves_of(pass, view);
  leaves.whole = view.whole || view.no_vis;
  if (view.no_cull) std::fill_n(&leaves.edges[0][0], 16, 0.0f);
  const float reach = view_reach(leaves);
  return cloud_distance(reach > 0 ? reach : far_units);
}

// Whether fog volume `row` of the map (-1: none) is laid over what lies in it.
bool fog_laid(const MaterialScene& scene, int32_t row) {
  return row >= 0 && size_t(row) < scene.fogs.size() && scene.fogs[size_t(row)].laid;
}

// A distance fog as the frame's block holds it (GpuFrame::distance).
void fill_distance_fog(const DistanceFog& fog, FogMeasure measure, float out[2][4]) {
  std::copy_n(fog.colour, 3, out[0]);
  out[0][3] = fog.density;
  out[1][0] = float(fog.form);
  out[1][1] = fog.start;
  out[1][2] = 1.0f / std::max(fog.end - fog.start, 1e-3f);
  out[1][3] = float(measure);
}

// What a draw of a material's gives way to (StageFog::flat): over another frame its flat fog by the
// draw's blend, in the classic picture the distance fog when the pass is `fogged`.
uint32_t fade_of(const MaterialDraw& d, const Pass& pass, const Material& m,
                 const MaterialDraw::State& state, bool fogged) {
  // Over a frame every draw gives way as its surface did, but a sky whose material takes no fog
  // stands clear in a game's own air there too.
  if (d.over && m.sky && !fogged && pass.fog.air.on()) return 0;
  if (d.over) return flat_fade(state);
  if (!fogged) return 0;
  if (m.sky) return pass.fog.sky.on() ? kSkyFog : 0;
  return pass.fog.air.on() ? kAirFog : 0;
}

// Stages one mesh that is not the map for a view: its vertices and indices into the frame's
// own buffers, a draw a stage of its material, and the fog's pass where it lies in fog.
void stage_mesh(MaterialDraw& d, const MaterialView& view, const Pass& pass, size_t which,
                const float forward[3]) {
  const PlacedMesh& mesh = view.meshes[which];
  const MaterialScene& scene = *d.scene;
  const SceneMaterial& sm = scene.materials[mesh.material];
  const Material& m = sm.material;
  const bool own_view = pass.frame == 0;
  if ((mesh.shown == 1 && !own_view) || (mesh.shown == 2 && own_view)) return;
  // Played on the GPU: its surface's own vertices and indices, sent once.
  const bool played = mesh.morph.surface >= 0 &&
                      size_t(mesh.morph.surface) < scene.morphs.surfaces.size() &&
                      size_t(mesh.morph.surface) < d.morph.sent_surfaces;
  if (m.sky || (!played && (mesh.indices.empty() || mesh.vertices.empty()))) return;
  if (d.staged.size() + records_of(sm, d.over) > d.record_room ||
      (!played && (d.own_staged.size() + mesh.vertices.size() > d.own_vertex_room ||
                   d.own_index_staged.size() + mesh.indices.size() > d.own_index_room))) {
    return;
  }
  uint32_t base = 0, first = 0, drawn = 0;
  StageMorph morph = stage_morph(scene.morphs, played ? mesh.morph : MeshMorph{}, mesh.light);
  if (played) {
    const SceneMorph& surface = scene.morphs.surfaces[size_t(mesh.morph.surface)];
    base = surface.first_vertex;
    first = surface.first_index;
    drawn = surface.index_count;
  } else {
    base = uint32_t(d.own_staged.size());
    first = uint32_t(d.own_index_staged.size());
    drawn = uint32_t(mesh.indices.size());
    d.own_staged.insert(d.own_staged.end(), mesh.vertices.begin(), mesh.vertices.end());
    d.own_index_staged.insert(d.own_index_staged.end(), mesh.indices.begin(), mesh.indices.end());
  }
  ++d.meshes_drawn;

  const bool in_fog = !view.unlit && fog_laid(scene, mesh.fog);
  StageFog fog;
  if (in_fog) fog = fog_on_frame(scene.fogs[size_t(mesh.fog)], pass.eye.at, forward, &mesh.place);
  // Its number among the living light's figures, −1 where it keeps the light it brings.
  const int32_t figure = which < view.figures.size() ? view.figures[which] : -1;
  StageEntity entity;
  std::copy_n(mesh.colour, 4, entity.colour);
  std::copy_n(mesh.rise, 3, entity.rise);
  const SceneRun unlit;  // a mesh has no lightmap page: a layer asking for one reads white
  const float clock = view.seconds - mesh.clock_from;
  const float seconds = material_seconds(m, clock);
  MaterialDraw::Call call;
  call.first = first;
  call.count = drawn;
  call.base = base;
  call.from = played ? 3 : 1;
  call.held = mesh.shown == 1;
  // Coming into being: every draw of it dissolves alike. Burning: every draw chars alike. Both
  // read the mesh's own frame in metres (`warp_from`'s last word).
  const bool warped = mesh.warp.shown < 1;
  const ge::render::MorphBurn& b = mesh.burn;
  const bool burnt = b.charred > 0 || b.embers > 0 || b.etched > 0;
  float warp[16] = {};
  ge::render::pack_warp(mesh.warp, warp);
  const auto keep = [&](StageRecord record) {
    place_record(pass.eye.at, &mesh.place, &record);
    std::copy_n(mesh.rise, 3, record.rise);  // its fog and lights move with its flames
    record.morph = morph;
    if (warped || burnt) {
      std::copy_n(warp, 16, record.warp);
      record.warp_from[3] = float(kUnitM);
    }
    if (warped) std::copy_n(mesh.warp_from, 3, record.warp_from);
    if (burnt) {
      record.burn[0] = b.charred;
      record.burn[1] = b.embers;
      record.burn[2] = b.etched;
      record.burn[3] = b.seed;
    }
    d.staged.push_back(record);
    d.calls.push_back(call);
  };
  const auto pipe = [&](const MaterialDraw::State& state) {
    return d.pipelines.at(pass.mirrored ? flipped(state) : state);
  };
  // A lit stage's pipeline under the living light, and the figure's number for the shader.
  const auto live = [&](const Stage& stage, const MaterialDraw::State& state, StageRecord* record) {
    morph.toward[3] = 0;
    if (figure < 0 || stage.colour != ColourFrom::diffuse_light) return;
    const auto it = d.living.pipelines.find(pass.mirrored ? flipped(state) : state);
    if (it == d.living.pipelines.end()) return;
    call.pipeline = it->second;
    morph.toward[3] = float(figure + 1);
    record->warp_from[3] = float(kUnitM);
  };
  const uint32_t own_light = d.over ? uint32_t(OverColour::light) : 0;
  const bool solid = d.over && view.surfaces && (played || mesh.lit) && sm.surface >= 0;
  for (int s = 0; s < m.drawn(); ++s) {
    const Stage& stage = m.stages[size_t(s)];
    call.first_picture = shown(scene, unlit, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
    call.second_picture = kWhitePicture;
    if (s == 0 && m.combine != Combine::none) {
      call.second_picture =
          shown(scene, unlit, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
    }
    StageRecord record = fill_stage(m, s, clock, scene.look, in_fog ? &fog : nullptr, &entity);
    if (s == 0 && solid) {
      call.second_picture = uint32_t(sm.surface);
      record.combine = kCombineSurface;
      record.layers[1] = record.layers[0];
      record.warp_from[3] = float(kUnitM);
    }
    StagePart parts[kStageParts];
    const int count = stage_parts(d.over, m, stage, parts, true);
    for (int p = 0; p < count; ++p) {
      call.pipeline = pipe(parts[p].state);
      live(stage, parts[p].state, &record);
      record.over = parts[p].over;
      record.fog.flat = fade_of(d, pass, m, parts[p].state, stage_takes_fog(m, s));
      call.under = record.over >= uint32_t(OverColour::under_blend);
      keep(record);
    }
    call.under = false;
  }
  morph.toward[3] = 0;
  if (in_fog && m.fog_pass != FogPass::none && d.pipelines.count(fog_state(m, d.over)) != 0) {
    call.pipeline = pipe(fog_state(m, d.over));
    call.first_picture = kFogPicture;
    call.second_picture = kWhitePicture;
    StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(mesh.fog)], fog, clock);
    cover.over = own_light != 0 ? uint32_t(OverColour::mist) : 0;
    cover.fog.flat = fade_of(d, pass, m, fog_state(m, d.over), stage_takes_fog(m, m.drawn() - 1));
    keep(cover);
    ++d.fog_passes;
  }
}

// Whether none of a brush model's run is drawn (the world's surfaces are left out by its sight).
bool all_left_out(const MaterialScene& scene, const SceneRun& run,
                  std::span<const uint8_t> left_out) {
  if (left_out.empty() || run.face_count == 0) return false;
  for (uint32_t f = run.first_face; f < run.first_face + run.face_count; ++f)
    if (const uint32_t s = scene.faces[f].surface; s >= left_out.size() || left_out[s] == 0)
      return false;
  return true;
}

// The moving lights' draws over a run a view has just staged (`first`, `count` and `from` its
// draw's): for its surfaces in the view with no light given, and again for those given some,
// every light any of them holds, over those surfaces' triangles.
template <typename Keep, typename Pipe>
void stage_run_lights(MaterialDraw& d, const MaterialView& view, const Pass& pass,
                      const SceneRun& run, const Material& m, const ScenePlace* place,
                      uint32_t first, uint32_t count, uint8_t from, const Keep& keep,
                      const Pipe& pipe) {
  const MaterialScene& scene = *d.scene;
  const std::vector<LightTurn>& turns = d.light_turns[pass.frame];
  const std::vector<uint32_t>& memory = d.light_memory.held;
  if (turns.empty() || memory.size() != turns.size()) return;
  const uint32_t live =
      d.lights.size() >= 32 ? ~0u : (uint32_t(1) << uint32_t(d.lights.size())) - 1;
  uint32_t held[2] = {0, 0};  // by its plain surfaces, by its lit ones
  for (uint32_t f = run.first_face; f < run.first_face + run.face_count; ++f) {
    const uint32_t s = scene.faces[f].surface;
    if (s >= turns.size()) continue;
    if (turns[s] == LightTurn::plain) held[0] |= memory[s];
    if (turns[s] == LightTurn::lit) held[1] |= memory[s];
  }
  for (int group = 0; group < 2; ++group) {
    const uint32_t lights = held[group] & live;
    if (lights == 0 || d.own_index_staged.size() + count > d.own_index_room) continue;
    const LightTurn wanted = group == 0 ? LightTurn::plain : LightTurn::lit;
    const auto mark = uint32_t(d.own_index_staged.size());
    for (uint32_t i = 0; i + 2 < count; i += 3) {
      uint32_t corner[3];
      for (uint32_t c = 0; c < 3; ++c) {
        corner[c] = from == 0 ? scene.indices[first + i + c] : d.own_index_staged[first + i + c];
      }
      const uint32_t face = corner[0] < d.vertex_face.size() ? d.vertex_face[corner[0]] : ~0u;
      if (face >= scene.faces.size()) continue;
      const uint32_t s = scene.faces[face].surface;
      if (s < turns.size() && turns[s] == wanted) {
        d.own_index_staged.insert(d.own_index_staged.end(), corner, corner + 3);
      }
    }
    const uint32_t listed = uint32_t(d.own_index_staged.size()) - mark;
    if (listed == 0) continue;
    for (size_t l = 0; l < d.lights.size() && d.staged.size() < d.record_room; ++l) {
      if ((lights >> l & 1) == 0) continue;
      const MovingLight& light = d.lights[l];
      float at[3] = {light.origin[0], light.origin[1], light.origin[2]};
      if (place != nullptr) into_place(*place, light.origin, at);
      MaterialDraw::Call call;
      call.pipeline = pipe(light_state(m, light));
      call.first_picture = d.light_view;
      call.first = mark;
      call.count = listed;
      call.from = 2;
      StageRecord lit = fill_light_pass(m, view.seconds, at, light.radius, light.colour);
      lit.fog.flat = fade_of(d, pass, m, light_state(m, light), false);
      for (int n = 0; n < light.times && d.staged.size() < d.record_room; ++n) {
        d.calls.push_back(call);
        keep(lit);
        ++d.light_draws;
      }
    }
  }
}

// A view's turn at the moving lights: the world's surfaces walked, then each placed model's.
void walk_lights(MaterialDraw& d, const MaterialView& view, const Pass& pass) {
  const LightView lit = leaves_of(pass, view);
  std::vector<LightTurn>& turns = d.light_turns[pass.frame];
  walk_world_lights(lit, d.light_surfaces, d.lights, &d.light_memory, &turns);
  for (size_t p = 0; p < view.models.size() && p < d.places.size(); ++p) {
    mark_model_lights(lit, view.models[p].model, d.places[p], d.light_surfaces, d.lights,
                      &d.light_memory, &turns);
  }
}

// Stages one view's draws and records after whatever the frame holds already.
// The sort of what an item draws.
float item_sort(const MaterialScene& scene, const MaterialDraw::Item& item) {
  return item.mesh >= 0 ? item.sort : scene.materials[scene.runs[item.run].material].material.sort;
}

void stage_pass(gpu::Device& device, MaterialDraw& d, const MaterialView& view, const Pass& pass) {
  const MaterialScene& scene = *d.scene;
  const float* eye = pass.eye.at;
  // Under air that hides everything past its end the view stops there.
  const bool ends = !d.over && view.distance.air.form == FogForm::linear;
  const float reach = far_from(scene, eye);
  const float far_units = ends ? std::min(reach, view.distance.air.end) : reach;
  float rows[4][4];
  eye_clip_rows(pass.eye, view, far_units, rows);
  if (pass.frame == 0) d.far_units = far_units;
  // Over another frame, that frame's own rows: its depth is what the stages are tested against.
  const bool behind = pass.frame == kSceneFrame;
  const float(*given)[4] = pass.frame == 0    ? view.clip
                           : behind           ? view.scene_clip
                           : pass.meshes_only ? view.mirror_clip
                                              : view.portal_clip;
  const float(*clip)[4] = d.over && given != nullptr ? given : rows;
  GpuFrame frame{};
  for (size_t col = 0; col < 4; ++col) {
    for (size_t row = 0; row < 4; ++row) frame.clip[col * 4 + row] = clip[row][col];
  }
  for (size_t k = 0; k < 3; ++k) frame.eye[k] = eye[k];
  std::copy_n(pass.keep, 4, frame.keep);
  if (d.over) {
    frame.over[0] = 1;
    frame.over[1] = float(1 << std::clamp(scene.look.display_bits, 0, 8));
    frame.over[2] = view.white_share;
    frame.over[3] = kOverLift;
    // The frame's flat fog, its density from a metre to a map unit (the stages measure the eye's
    // distance in map units).
    const float(&fog)[2][4] = behind ? view.scene_fog : view.flat_fog;
    std::copy_n(fog[0], 4, frame.flat_fog);
    std::copy_n(fog[1], 4, frame.flat_more);
    frame.flat_fog[3] = fog[0][3] * float(kUnitM);
    // Its fog in areas, read at this frame's pixels: none in a portal's view.
    if (pass.frame == 0) std::copy_n(view.area_screen, 2, frame.screen);
    if (pass.frame == 0 && view.area_fog[0] > 0 && d.fog_view) {
      frame.area[0] = view.area_fog[0];
      frame.area[1] = view.area_fog[1];
      frame.area[2] = float(kUnitM);
      frame.area[3] = view.area_fog[1] * view.area_fog[2];
    }
  }
  // Over a frame the flat fog stands for them, but the sky's own keeps its colour (`fog_shown`).
  if (d.over) {
    fill_distance_fog(pass.fog.sky, view.distance.measure, frame.distance[1]);
  } else {
    const DistanceFog* fogs[2] = {&pass.fog.air, &pass.fog.sky};
    for (size_t k = 0; k < 2; ++k)
      fill_distance_fog(*fogs[k], view.distance.measure, frame.distance[k]);
  }
  const uint32_t own_light = d.over ? uint32_t(OverColour::light) : 0;
  device.queue.WriteBuffer(d.frames[pass.frame], 0, &frame, sizeof frame);

  // A sprite's left is the picture's: a mirror's view has it the other way.
  Axes axes;
  for (int k = 0; k < 3; ++k) {
    axes.forward[k] = pass.eye.ahead[k];
    axes.left[k] = pass.mirrored ? -pass.eye.left[k] : pass.eye.left[k];
    axes.up[k] = pass.eye.up[k];
  }
  const auto pipe = [&](const MaterialDraw::State& state) {
    return d.pipelines.at(pass.mirrored ? flipped(state) : state);
  };
  const SceneSight sight = sight_of(pass, view);
  if (view.cast.on && !behind) {
    const CastView caster{pass.frame, clip, pass.keep, pass.mirrored, &sight};
    stage_cast_view(d.cast, view.cast, scene,
                    view.meshes.first(std::min<size_t>(view.meshes.size(), d.mesh_room.meshes)),
                    caster);
  }
  // Over another frame every portal's surface is a window first: the one the frame looks
  // through shows that view's picture, the others nothing (their material's stages are then
  // played over black, as over a frame that started cleared). The view's own portal is not in
  // its view: it lies on the plane the view is cut by.
  if (d.over && !pass.meshes_only && d.pipelines.count(kWindowState) != 0) {
    for (size_t i = 0; i < scene.portals.size() && d.staged.size() < d.record_room; ++i) {
      const bool through = int32_t(i) == pass.through;
      if (through && pass.frame != 0) continue;
      const bool shows = through && d.window_picture != ~0u;
      MaterialDraw::Call call;
      call.pipeline = d.pipelines.at(kWindowState);
      call.first_picture = shows ? d.window_picture : kWhitePicture;
      call.second_picture = kWhitePicture;
      call.first = scene.portals[i].first;
      call.count = scene.portals[i].count;
      d.calls.push_back(call);
      StageRecord window;
      window.over = uint32_t(shows ? OverColour::window : OverColour::unlit);
      // Moved as the surface's stages are (a portal's waving disc), or they would fall behind
      // the window where it lies nearer.
      const uint32_t mat = scene.portals[i].material;
      if (mat < scene.materials.size())
        keep_deforms(scene.materials[mat].material, view.seconds, &window);
      place_record(eye, nullptr, &window);
      d.staged.push_back(window);
    }
  }
  uint32_t sky_runs = 0;
  const SceneRun no_page;  // no lightmap page
  // The sun follows the last sky of the frame, drawn by the first one that shows.
  const MaterialDraw::Item* last_sky = nullptr;
  for (const MaterialDraw::Item& item : d.items) {
    if (item.mesh < 0 && item.placed < 0 &&
        scene.materials[scene.runs[item.run].material].material.sky)
      last_sky = &item;
  }
  const SceneMaterial* sun_of = nullptr;
  float away = 0;  // the clouds, once a sky is met
  bool solid = pass.frame == 0;
  for (const MaterialDraw::Item& item : d.items) {
    if (solid && item_sort(scene, item) > sort_class::kOpaque) {
      solid = false;
      d.solid_calls = uint32_t(d.calls.size());
    }
    // The scene behind the sky holds the world's own surfaces alone.
    if (pass.frame == kSceneFrame && (item.mesh >= 0 || item.placed >= 0)) continue;
    if (item.mesh >= 0) {
      stage_mesh(d, view, pass, size_t(item.mesh), axes.forward);
      continue;
    }
    if (pass.meshes_only) continue;
    const SceneRun& run = scene.runs[item.run];
    // The material that draws it: its own, or the one a swap puts in its place.
    const MaterialSwap* swap = swap_of(view, scene, run.material);
    const SceneMaterial& sm = scene.materials[swap != nullptr ? swap->to : run.material];
    const Material& m = sm.material;
    const float clock = view.seconds - (swap != nullptr ? swap->clock_from : 0.0f);
    // Room for everything the run can stage, or the frame stops here.
    if (d.staged.size() + records_of(sm, d.over) > d.record_room) break;
    const ScenePlace* place = item.placed >= 0 ? &d.places[size_t(item.placed)] : nullptr;
    if (place == nullptr && view.no_world) continue;  // the world's own runs and its sky
    if (place != nullptr && all_left_out(scene, run, view.left_out)) continue;
    const auto keep = [&](StageRecord record) {
      place_record(eye, place, &record);
      d.staged.push_back(record);
    };
    const bool in_fog = !view.unlit && fog_laid(scene, run.fog);
    const SceneRun& lit = view.unlit ? no_page : run;  // whose lightmap page a layer reads
    StageFog fog;
    if (in_fog) fog = fog_on_frame(scene.fogs[size_t(run.fog)], eye, axes.forward, place);
    const StageFog* fogged = in_fog ? &fog : nullptr;
    const bool fog_pass = in_fog && m.fog_pass != FogPass::none;
    if (m.sky) {
      if (view.no_sky) continue;
      if (!pass.fog.draws_sky || place != nullptr || sky_runs++ >= d.sky_room) continue;
      if (sky_runs == 1) away = pass.fog.sky_near ? kSkyFogReach : clouds_of(pass, view, far_units);
      SkyFace faces[6];
      sky_faces(scene, run, eye, faces);
      const bool shows = std::any_of(faces, faces + 6, [](const SkyFace& f) { return f.drawn; });
      if (shows && sun_of == nullptr && sm.sun >= 0 && !view.no_sun) sun_of = &sm;
      const float box_units = far_units / kSkyInside;  // its corners inside the far plane
      if (sm.sky_box) {
        for (int f = 0; f < 6; ++f) {
          if (!faces[f].drawn) continue;
          ++d.sky_faces_drawn;
          const auto [first, count] = stage_sky_face(d, f, faces[f], eye, box_units, false, 0);
          MaterialDraw::Call call;
          call.pipeline = pipe(kSkyBoxState);
          call.first_picture = sm.sky_pictures[size_t(f)];
          call.first = first;
          call.count = count;
          call.from = 1;
          d.calls.push_back(call);
          StageRecord box;
          for (int c = 0; c < 3; ++c) box.add[c] = 255.0f * scene.look.light_scale;
          box.add[3] = 255;
          box.unfloored = 1;
          box.at_far = 1;
          box.over = own_light;
          box.fog.flat = fade_of(d, pass, m, kSkyBoxState, false);
          box.layers[0].coords = 1;
          keep(box);
        }
      }
      // The cloud layers: every face but the one underfoot, on a cube whose distance a fog and a
      // layer that ripples read.
      for (int f = 0; f < 5 && m.cloud_height != 0 && m.drawn() > 0; ++f) {
        if (!faces[f].drawn) continue;
        const auto [first, count] = stage_sky_face(d, f, faces[f], eye, away, true, m.cloud_height);
        const bool as_shown = scene.look.sky_as_shown && d.over && clouds_over_sky(m);
        for (int s = 0; s < m.drawn(); ++s) {
          const Stage& stage = m.stages[size_t(s)];
          MaterialDraw::Call call;
          const float seconds = material_seconds(m, view.seconds);
          call.first_picture =
              shown(scene, lit, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
          if (s == 0 && m.combine != Combine::none) {
            call.second_picture =
                shown(scene, lit, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
          }
          call.first = first;
          call.count = count;
          call.from = 1;
          StageRecord layer = fill_stage(m, s, view.seconds, scene.look, fogged);
          layer.at_far = 1;
          StagePart parts[kStageParts];
          const int part_count = stage_parts(d.over, m, stage, parts);
          if (s == 1 && as_shown) {
            // In place of the blend: both layers in one draw that covers the first's.
            const StageRecord below = fill_stage(m, 0, view.seconds, scene.look, fogged);
            if (std::equal(below.add, below.add + 3, layer.add) &&
                std::equal(below.sign, below.sign + 3, layer.sign) &&
                std::equal(below.scale, below.scale + 3, layer.scale)) {
              layer.layers[1] = below.layers[0];
              call.second_picture =
                  shown(scene, lit, m.stages[0].layers[0], sm.pictures[0][0], seconds);
              stage_parts(true, m, m.stages[0], parts);
              parts[0].over = uint32_t(OverColour::two_layers);
            }
          }
          for (int p = 0; p < part_count; ++p) {
            call.pipeline = pipe(sky_state(parts[p].state));
            d.calls.push_back(call);
            layer.over = parts[p].over;
            layer.fog.flat = fade_of(d, pass, m, parts[p].state, stage_takes_fog(m, s));
            keep(layer);
          }
        }
        if (fog_pass) {
          MaterialDraw::Call call;
          call.pipeline = pipe(fog_state(m, d.over));
          call.first_picture = kFogPicture;
          call.first = first;
          call.count = count;
          call.from = 1;
          d.calls.push_back(call);
          StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(run.fog)], fog, view.seconds);
          cover.at_far = 1;
          cover.over = own_light != 0 ? uint32_t(OverColour::mist) : 0;
          cover.fog.flat =
              fade_of(d, pass, m, fog_state(m, d.over), stage_takes_fog(m, m.drawn() - 1));
          keep(cover);
          ++d.fog_passes;
        }
      }
      if (&item == last_sky && sun_of != nullptr)
        stage_sun(d, *sun_of, {eye, away, view.seconds, pass.fog.sky.on() ? kSkyFog : 0});
      continue;
    }
    // A sprite run's faces are built for this eye; any other run draws the map's own.
    uint32_t first = run.first, count = run.count;
    const bool sprites = run.sprites != 0 && run.quad_count != 0 &&
                         d.own_staged.size() + size_t(run.quad_count) * 4 <= d.own_vertex_room;
    if (sprites) {
      // The eye's axes as the model sees them.
      Axes seen = axes;
      if (place != nullptr) {
        for (int k = 0; k < 3; ++k) {
          const float* axis = place->axis[k];
          seen.forward[k] =
              axes.forward[0] * axis[0] + axes.forward[1] * axis[1] + axes.forward[2] * axis[2];
          seen.left[k] = axes.left[0] * axis[0] + axes.left[1] * axis[1] + axes.left[2] * axis[2];
          seen.up[k] = axes.up[0] * axis[0] + axes.up[1] * axis[1] + axes.up[2] * axis[2];
        }
      }
      first = uint32_t(d.own_index_staged.size());
      for (uint32_t q = 0; q < run.quad_count; ++q) {
        const SceneQuad& quad = scene.quads[run.first_quad + q];
        const auto base = uint32_t(d.own_staged.size());
        SceneVertex corners[4] = {};
        sprite_quad(scene, quad, run.sprites, seen.forward, seen.left, seen.up, corners);
        d.own_staged.insert(d.own_staged.end(), corners, corners + 4);
        if (run.sprites == 1) {
          for (const uint32_t i : {0u, 3u, 1u, 3u, 2u, 1u}) d.own_index_staged.push_back(base + i);
        } else {
          const uint32_t* own = &scene.indices[run.first + size_t(q) * 6];
          for (uint32_t i = 0; i < 6 && size_t(q) * 6 + i < run.count; ++i) {
            d.own_index_staged.push_back(base + (own[i] - quad.vertex));
          }
        }
        ++d.sprites_drawn;
      }
      count = uint32_t(d.own_index_staged.size()) - first;
    }
    uint8_t from = sprites ? 1 : 0;
    if (!sprites && d.own_index_staged.size() + run.count <= d.own_index_room) {
      // The eye as the run's model sees it.
      float at[3], ahead[3];
      for (int k = 0; k < 3; ++k) {
        const float* axis = place != nullptr ? place->axis[k] : nullptr;
        at[k] = place == nullptr ? eye[k]
                                 : (eye[0] - place->origin[0]) * axis[0] +
                                       (eye[1] - place->origin[1]) * axis[1] +
                                       (eye[2] - place->origin[2]) * axis[2];
        ahead[k] = place == nullptr ? axes.forward[k]
                                    : axes.forward[0] * axis[0] + axes.forward[1] * axis[1] +
                                          axes.forward[2] * axis[2];
      }
      const auto mark = uint32_t(d.own_index_staged.size());
      // A brush model's run is held to nothing but the curves' switch.
      SceneSight bare;
      bare.no_patches = view.no_curves;
      const SceneSight* within =
          place == nullptr && !view.whole ? &sight : (view.no_curves ? &bare : nullptr);
      const RunDrawn drawn =
          run_drawn(scene, run, within, at, ahead, &d.own_index_staged, &d.faces_hidden, d.over);
      if (drawn == RunDrawn::none) {
        ++d.runs_hidden;
        continue;
      }
      if (drawn == RunDrawn::listed) {
        first = mark;
        count = uint32_t(d.own_index_staged.size()) - mark;
        from = 2;
        ++d.runs_listed;
      }
    }
    for (int s = 0; s < m.drawn() && d.staged.size() + 2 <= d.record_room; ++s) {
      const Stage& stage = m.stages[size_t(s)];
      const float seconds = material_seconds(m, clock);
      MaterialDraw::Call call;
      call.first_picture = shown(scene, lit, stage.layers[0], sm.pictures[size_t(s)][0], seconds);
      call.second_picture = kWhitePicture;
      if (s == 0 && m.combine != Combine::none) {
        call.second_picture =
            shown(scene, lit, stage.layers[1], sm.pictures[size_t(s)][1], seconds);
      }
      call.first = first;
      call.count = count;
      call.from = from;
      StageRecord record = fill_stage(m, s, clock, scene.look, fogged);
      StagePart parts[kStageParts];
      const bool hazy = scene.look.mist_as_shown && pass.frame == kSceneFrame && is_haze(m);
      const bool shown_mist = scene.look.mist_as_shown && pass.frame != 1 && is_mist(m);
      const int part_count = stage_parts(d.over, m, stage, parts, shown_mist || hazy);
      if (d.over && hazy) parts[0].over = uint32_t(OverColour::haze);
      for (int p = 0; p < part_count; ++p) {
        call.pipeline = pipe(parts[p].state);
        call.under = parts[p].over == uint32_t(OverColour::under_blend) ||
                     parts[p].over == uint32_t(OverColour::haze);
        d.calls.push_back(call);
        record.over = parts[p].over;
        record.fog.flat = fade_of(d, pass, m, parts[p].state, stage_takes_fog(m, s));
        keep(record);
      }
    }
    const uint32_t lights_before = d.light_draws;
    if (!d.lights.empty() && !sprites && takes_moving_lights(m)) {
      stage_run_lights(d, view, pass, run, m, place, first, count, from, keep, pipe);
    }
    if (fog_pass && d.staged.size() < d.record_room) {
      MaterialDraw::Call call;
      call.pipeline = pipe(fog_state(m, d.over));
      call.first_picture = kFogPicture;
      call.first = first;
      call.count = count;
      call.from = from;
      d.calls.push_back(call);
      StageRecord cover = fill_fog_pass(m, scene.fogs[size_t(run.fog)], fog, clock);
      cover.over = own_light != 0 ? uint32_t(OverColour::mist) : 0;
      // A light's pass leaves the fog on for the cover after it, whatever the stages asked.
      cover.fog.flat = fade_of(d, pass, m, fog_state(m, d.over),
                               d.light_draws != lights_before || stage_takes_fog(m, m.drawn() - 1));
      keep(cover);
      ++d.fog_passes;
    }
  }
}

}  // namespace detail::material_draw

namespace detail::material_draw {

// The surfaces of the view's map in sight from `at` (empty: every one), kept in `kept`, which is
// worked out again only when the leaf or the areas changed.
std::span<const uint8_t> sight_of_map(const MaterialView& view, const float at[3],
                                      MaterialDraw::MapSight* kept) {
  if (view.sight == nullptr || view.whole || view.no_vis) return {};
  const uint32_t leaf = leaf_at(*view.sight, at);
  if (kept->map != view.sight || kept->leaf != leaf ||
      !std::ranges::equal(kept->areas, view.areas) ||
      !std::ranges::equal(kept->left_out, view.left_out)) {
    kept->map = view.sight;
    kept->leaf = leaf;
    kept->areas.assign(view.areas.begin(), view.areas.end());
    potentially_visible(*view.sight, leaf, &kept->surfaces, view.areas);
    kept->left_out.assign(view.left_out.begin(), view.left_out.end());
    for (size_t s = 0; s < std::min(kept->surfaces.size(), kept->left_out.size()); ++s)
      if (kept->left_out[s] != 0) kept->surfaces[s] = 0;
    LeafView stands;
    stands.map = view.sight;
    stands.leaf = leaf;
    stands.areas = kept->areas;
    leaves_in_sight(stands, &kept->leaves);
  }
  return kept->surfaces;
}

}  // namespace detail::material_draw

float clouds_away(const MaterialView& view, const float* from) {
  if (view.sight == nullptr) return 0;
  Pass pass;
  pass.eye = eye_of(view);
  if (from != nullptr) std::copy_n(from, 3, pass.eye.at);
  std::copy_n(pass.eye.at, 3, pass.sight_from);
  pass.areas = view.areas;
  return clouds_of(pass, view, 0);
}

bool material_portal(MaterialDraw& d, const MaterialView& view, PortalView* out) {
  const MaterialScene& scene = *d.scene;
  const SceneEye eye = eye_of(view);
  if (scene.portals.empty()) return false;
  const std::span<const uint8_t> seen =
      sight_of_map(view, view.sight_at != nullptr ? view.sight_at : eye.at, &d.seen[0]);
  float rows[4][4];
  eye_clip_rows(eye, view, far_from(scene, eye.at), rows);
  return portal_view(scene, view.portals, eye, rows, view.seconds, out, seen);
}

void show_video_frame(gpu::Device& device, MaterialDraw& d, uint32_t picture,
                      const ScenePicture& frame) {
  if (d.scene == nullptr || picture >= d.scene->pictures.size() || picture >= d.textures.size())
    return;
  const ScenePicture& kept = d.scene->pictures[picture];
  if (frame.levels.empty() || frame.width != kept.width || frame.height != kept.height) return;
  wgpu::TexelCopyTextureInfo to{};
  to.texture = d.textures[picture];
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = frame.width * 4;
  rows.rowsPerImage = frame.height;
  const wgpu::Extent3D size{frame.width, frame.height, 1};
  device.queue.WriteTexture(&to, frame.levels[0].data(), frame.levels[0].size(), &rows, &size);
}

void prepare_material_draw(gpu::Device& device, MaterialDraw& d, const MaterialView& view) {
  const MaterialScene& scene = *d.scene;
  if (send_morphs(device, scene.morphs, d.morph)) make_frame_groups(device, d);
  d.calls.clear();
  d.staged.clear();
  d.own_staged.clear();
  d.own_index_staged.clear();
  d.sky_faces_drawn = 0;
  d.fog_passes = 0;
  d.sprites_drawn = 0;
  d.meshes_drawn = 0;
  d.light_draws = 0;
  d.runs_listed = d.runs_hidden = d.faces_hidden = 0;
  d.portal_calls = d.scene_calls = 0;
  d.mirrors = false;
  clear_cast_shadows(d.cast);
  d.portal_drawn = -1;
  const SkyScene& far_land = view.distance.scene;
  const bool has_scene = far_land.on && (!d.over || view.scene_clip != nullptr);
  const uint32_t views =
      1 + (has_scene ? 1 : 0) + (!scene.portals.empty() || view.mirror_clip != nullptr ? 1 : 0);
  if ((has_scene || view.mirror_clip != nullptr) && d.views_room < views) {
    make_view_room(device, d, views);
    make_frame_groups(device, d);
  }
  const DistanceFog& air = has_scene ? far_land.fog : view.distance.air;
  for (int k = 0; k < 3; ++k) {
    d.clear[k] = air.form == FogForm::linear ? std::clamp(air.colour[k], 0.0f, 1.0f) : 0.0f;
  }
  // The world's runs and each placed model's, then in drawing order: by the material's place,
  // a placed model before the world, an earlier model before a later one, then by fog.
  d.items.clear();
  d.places.clear();
  if (!d.model_runs.empty()) {
    for (const uint32_t r : d.model_runs[0]) {
      d.items.push_back({scene.runs[r].order * 2 + 2, 0.0f, ~0u, scene.runs[r].fog, r, -1, -1});
    }
  }
  for (size_t p = 0; p < view.models.size(); ++p) {
    const PlacedModel& placed = view.models[p];
    const Axes turned = axes_of(placed.pitch, placed.yaw, placed.roll);
    ScenePlace place;
    for (int k = 0; k < 3; ++k) {
      place.origin[k] = placed.origin[k];
      place.axis[0][k] = turned.forward[k];
      place.axis[1][k] = turned.left[k];
      place.axis[2][k] = turned.up[k];
    }
    d.places.push_back(place);
    if (placed.model == 0 || placed.model >= d.model_runs.size()) continue;
    for (const uint32_t r : d.model_runs[placed.model]) {
      d.items.push_back(
          {scene.runs[r].order * 2 + 2, 0.0f, uint32_t(p), scene.runs[r].fog, r, int32_t(p), -1});
    }
  }
  // A mesh that is not the map: after the runs that sort no later than its material, among
  // meshes by the sort, then the material, then the game's order.
  for (size_t i = 0; i < view.meshes.size() && i < d.mesh_room.meshes; ++i) {
    const PlacedMesh& mesh = view.meshes[i];
    if (mesh.material >= scene.materials.size()) continue;
    const float sort = scene.materials[mesh.material].material.sort;
    d.items.push_back({orders_up_to(scene, sort) * 2 + 1, sort, mesh.material, mesh.fog,
                       uint32_t(i), -1, int32_t(i)});
  }
  std::sort(d.items.begin(), d.items.end(),
            [](const MaterialDraw::Item& a, const MaterialDraw::Item& b) {
              return std::tie(a.order, a.sort, a.rank, a.fog, a.run) <
                     std::tie(b.order, b.sort, b.rank, b.fog, b.run);
            });

  // The view through a portal or a mirror first, then the frame's own over it. Over another
  // frame a view is looked through only when that frame drew it too (its rows are given).
  Pass own;
  own.eye = eye_of(view);
  own.fog = view_fog(view.distance, false);
  // Over a frame a sky with no scene behind it is played whatever the air: its fog hides it.
  if (d.over && !has_scene) own.fog.draws_sky = true;
  PortalView seen;
  const bool found = material_portal(d, view, &seen);
  const bool looks = found && (!d.over || view.portal_clip != nullptr);
  std::copy_n(view.sight_at != nullptr ? view.sight_at : own.eye.at, 3, own.sight_from);
  own.seen = sight_of_map(view, own.sight_from, &d.seen[0]);
  if (!own.seen.empty()) own.leaves = d.seen[0].leaves;
  own.areas = view.areas;
  Pass first;
  if (looks) {
    first.eye = seen.eye;
    std::copy_n(seen.keep, 4, first.keep);
    first.mirrored = seen.mirrored;
    first.frame = 1;
    first.fog = own.fog;
    first.seen = sight_of_map(view, seen.sight_from, &d.seen[1]);
    if (!first.seen.empty()) first.leaves = d.seen[1].leaves;
    std::copy_n(seen.sight_from, 3, first.sight_from);
    first.areas = view.areas;
    first.through = own.through = int32_t(seen.portal);
  }
  // The frame's moving lights: the eye's own view walks the map first, then the view looked
  // through; both are drawn by what the surfaces hold after the two.
  d.lights.clear();
  d.light_turns[0].clear();
  d.light_turns[1].clear();
  if (d.light_room > 0 && view.sight != nullptr && !view.unlit) {
    for (const MovingLight& light : view.lights) {
      if (!(light.radius > 0) || d.lights.size() >= d.light_room) continue;
      d.lights.push_back(light);
      if (scene.look.grey_light) grey_light(d.lights.back().colour);  // r_colored_lights 0
    }
  }
  if (!d.lights.empty()) {
    if (d.light_surfaces.empty()) d.light_surfaces = light_surfaces(*view.sight, scene);
    walk_lights(d, view, own);
    if (looks) walk_lights(d, view, first);
  }
  if (has_scene) {
    Pass behind;
    behind.eye = own.eye;
    std::copy_n(far_land.eye, 3, behind.eye.at);
    behind.frame = kSceneFrame;
    behind.fog = view_fog(view.distance, true);
    MaterialView open = view;
    open.areas = {};
    behind.seen = sight_of_map(open, far_land.eye, &d.seen[kSceneFrame]);
    if (!behind.seen.empty()) behind.leaves = d.seen[kSceneFrame].leaves;
    std::copy_n(far_land.eye, 3, behind.sight_from);
    stage_pass(device, d, view, behind);
    d.scene_calls = d.portal_calls = uint32_t(d.calls.size());
  }
  if (looks) {
    stage_pass(device, d, view, first);
    d.portal_calls = uint32_t(d.calls.size());
    d.portal_drawn = int32_t(seen.portal);
  }
  if (d.over && !looks && view.mirror_clip != nullptr && !view.meshes.empty()) {
    Pass mirror;
    mirror.eye = view.mirror_eye;
    std::copy_n(view.mirror_keep, 4, mirror.keep);
    mirror.frame = 1;
    mirror.fog = own.fog;
    mirror.meshes_only = true;
    stage_pass(device, d, view, mirror);
    d.portal_calls = uint32_t(d.calls.size());
    d.mirrors = true;
  }
  d.solid_calls = ~0u;  // the pass says where its solid part ends
  stage_pass(device, d, view, own);
  d.solid_calls = std::min(d.solid_calls, uint32_t(d.calls.size()));
  if (!d.staged.empty()) {
    device.queue.WriteBuffer(d.records, 0, d.staged.data(), d.staged.size() * sizeof(StageRecord));
  }
  if (!d.own_staged.empty()) {
    device.queue.WriteBuffer(d.own_vertices, 0, d.own_staged.data(),
                             d.own_staged.size() * sizeof(SceneVertex));
  }
  if (!d.own_index_staged.empty()) {
    device.queue.WriteBuffer(d.own_indices, 0, d.own_index_staged.data(),
                             d.own_index_staged.size() * sizeof(uint32_t));
  }
  // The frame shown as it is made, when the view asks.
  d.overdraw = 0;
  d.lines.count = 0;
  d.sheet.count = 0;
  send_cast_shadows(device, d.cast);
  if (view.show_images > 0) {
    std::vector<std::pair<uint32_t, uint32_t>> sizes;
    sizes.reserve(scene.pictures.size());
    for (const ScenePicture& p : scene.pictures) sizes.emplace_back(p.width, p.height);
    prepare_material_sheet(device, d.sheet, sizes, view.show_images);
    clear_cast_shadows(d.cast);  // the sheet stands in the frame's place
  }
  if (view.show_tris || view.show_normals || view.measure_overdraw) {
    float rows[4][4];
    if (view.clip != nullptr) {
      for (int k = 0; k < 4; ++k) std::copy_n(view.clip[k], 4, rows[k]);
    } else {
      eye_clip_rows(own.eye, view, d.far_units, rows);
    }
    gather_material_lines(d, view, rows, &d.line_points, &d.overdraw);
    prepare_material_lines(device, d.lines, d.line_points, rows, view.white_share);
  }
}

}  // namespace ge::brush::app
