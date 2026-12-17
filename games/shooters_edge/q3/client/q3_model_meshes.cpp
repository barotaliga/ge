// Quake III models as meshes of the classic picture (q3_model_meshes.hpp).
//
// ge:summary The Quake III model mesh builder: looks, the mesh list, a model and a figure a frame
// ge:keywords q3 q3-figure q3_model_look add_q3_model add_q3_figure mesh-list entity-light
// ge:skill classic brush morph render
// ge:test tests/shooters_edge_q3_model_meshes_test.cpp
#include "shooters_edge/q3/client/q3_model_meshes.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

#include "brush/app/grid_light.hpp"

namespace ge::classic::app {

namespace ba = brush::app;

namespace {

// Whether `m` is the stand-in: the one stage of the picture drawn for a missing one.
bool stands_in(const brush::Material& m) {
  return m.stages.size() == 1 && m.stages[0].layers[0].frames.size() == 1 &&
         m.stages[0].layers[0].frames[0].kind == brush::PictureKind::stand_in;
}

// The places alone of `m` between two frames, as `morph::blend_frames` makes them.
void blend_places(const morph::Model& m, int before, int frame, float back,
                  std::vector<float>& out) {
  out.clear();
  const auto frames = int(m.frames.size());
  if (frames == 0) return;
  if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
  const std::vector<float>& to = m.frames[size_t(frame)].positions;
  if (before == frame || back == 0) {
    out = to;
    return;
  }
  const std::vector<float>& from = m.frames[size_t(before)].positions;
  out.resize(to.size());
  const float rest = 1.0f - back;
  for (size_t i = 0; i < to.size() && i < from.size(); ++i) out[i] = from[i] * back + to[i] * rest;
}

// `surface` of `level` kept in `scene` to play on the GPU, once whatever the skin: its rows'
// texture coordinates and indices, every frame's places and directions.
int32_t morph_surface(ba::MaterialScene& scene, const morph::Model& level,
                      const morph::Surface& surface) {
  const auto frames = uint32_t(level.frames.size());
  const uint32_t first = surface.first_vertex, count = surface.vertex_count;
  const int32_t kept = ba::morph_of(scene.morphs, &surface);
  if (kept >= 0) {
    const ba::SceneMorph& m = scene.morphs.surfaces[size_t(kept)];
    if (m.vertex_count == count && m.frames == frames) return kept;
  }
  if (frames == 0 || count == 0 || size_t(first + count) * 2 > level.st.size() ||
      size_t(surface.first_index) + surface.index_count > level.indices.size()) {
    return -1;
  }
  std::vector<float> places, directions;
  places.reserve(size_t(count) * frames * 3);
  directions.reserve(size_t(count) * frames * 3);
  for (const morph::Frame& f : level.frames) {
    if (size_t(first + count) * 3 > f.positions.size() || first + count > f.packed_normals.size())
      return -1;
    places.insert(places.end(), f.positions.begin() + std::ptrdiff_t(first) * 3,
                  f.positions.begin() + std::ptrdiff_t(first + count) * 3);
    for (uint32_t v = first; v < first + count; ++v) {
      float n[3];
      morph::unpack_normal(f.packed_normals[v], n);
      directions.insert(directions.end(), n, n + 3);
    }
  }
  std::vector<uint32_t> indices(surface.index_count);
  for (uint32_t i = 0; i < surface.index_count; ++i)
    indices[i] = level.indices[surface.first_index + i] - first;
  return ba::add_morph(
      scene.morphs, &surface,
      std::span<const float>(level.st).subspan(size_t(first) * 2, size_t(count) * 2), indices,
      places, directions, count, frames);
}

}  // namespace

Q3ModelLook q3_model_look(ba::MaterialScene& scene, const brush::MaterialBook& book,
                          const ba::PictureSource& pictures, const content::Q3Model& model,
                          const morph::SkinFile* skin, int skin_number) {
  Q3ModelLook look;
  for (const morph::Model& level : model.levels) {
    std::vector<uint32_t>& row = look.rows.emplace_back();
    std::vector<int32_t>& played = look.morphs.emplace_back();
    for (const morph::Surface& surface : level.surfaces) {
      played.push_back(morph_surface(scene, level, surface));
      bool named = skin == nullptr;
      for (size_t i = 0; skin != nullptr && i < skin->pairs.size() && !named; ++i) {
        named = skin->pairs[i].surface == surface.name;
      }
      // A surface no line of the skin file names is drawn with the stand-in.
      if (!named) {
        row.push_back(ba::add_entity_material(scene, book, pictures, {}));
        continue;
      }
      const std::string_view material = morph::surface_material(surface, skin, skin_number);
      // A skin file's material whose definition did not read draws the stages read before the
      // fault, which may be none, and one that is neither a script nor a picture draws nothing;
      // a model's own in either state is the scene's stand-in, as on a map.
      const brush::Material* written = skin != nullptr ? book.find(material) : nullptr;
      const bool unread = written != nullptr && written->refused();
      if (unread && book.find_part_read(material) == nullptr) {
        row.push_back(kQ3NoMaterial);
        continue;
      }
      const uint32_t made = ba::add_entity_material(
          scene, book, pictures, material, unread ? ba::Unread::part_read : ba::Unread::stand_in);
      const bool nothing =
          skin != nullptr && written == nullptr && stands_in(scene.materials[made].material);
      row.push_back(nothing ? kQ3NoMaterial : made);
    }
  }
  return look;
}

void Q3MeshList::clear() {
  vertices_.clear();
  indices_.clear();
  meshes_.clear();
  ranges_.clear();
}

std::span<const ba::PlacedMesh> Q3MeshList::placed() {
  for (size_t i = 0; i < meshes_.size(); ++i) {
    const Range& r = ranges_[i];
    meshes_[i].vertices = {vertices_.data() + r.first_vertex, r.vertex_count};
    meshes_[i].indices = {indices_.data() + r.first_index, r.index_count};
  }
  return meshes_;
}

void Q3MeshList::warp(size_t first, size_t count, const ge::render::MorphWarp& warp,
                      const float from[3]) {
  for (size_t i = first; i < first + count && i < meshes_.size(); ++i) {
    meshes_[i].warp = warp;
    std::copy_n(from, 3, meshes_[i].warp_from);
  }
}

void Q3MeshList::burn(size_t first, size_t count, const ge::render::MorphBurn& burn) {
  for (size_t i = first; i < first + count && i < meshes_.size(); ++i) meshes_[i].burn = burn;
}

ba::MeshRoom Q3MeshList::room() const {
  return {uint32_t(meshes_.size()), uint32_t(vertices_.size()), uint32_t(indices_.size())};
}

Q3MeshList::Open Q3MeshList::add(const ba::PlacedMesh& mesh, uint32_t vertex_count,
                                 uint32_t index_count) {
  ranges_.push_back(
      {uint32_t(vertices_.size()), vertex_count, uint32_t(indices_.size()), index_count});
  meshes_.push_back(mesh);
  vertices_.resize(vertices_.size() + vertex_count);
  indices_.resize(indices_.size() + index_count);
  return {{vertices_.data() + ranges_.back().first_vertex, vertex_count},
          {indices_.data() + ranges_.back().first_index, index_count}};
}

std::span<ba::SceneVertex> Q3MeshList::append(const Q3MeshList& from, size_t first) {
  const size_t start = vertices_.size();
  for (size_t m = first; m < from.meshes_.size(); ++m) {
    const Range& r = from.ranges_[m];
    const Open open = add(from.meshes_[m], r.vertex_count, r.index_count);
    std::copy_n(from.vertices_.begin() + std::ptrdiff_t(r.first_vertex), r.vertex_count,
                open.vertices.begin());
    std::copy_n(from.indices_.begin() + std::ptrdiff_t(r.first_index), r.index_count,
                open.indices.begin());
  }
  return {vertices_.data() + start, vertices_.size() - start};
}

namespace {

// The triangles of `surface` the viewer's own body leaves out (`Q3OwnCut`), folded to a point.
template <typename Indices>
void cut_own_body(const Q3ModelOnFrame& on, const float (&axis)[3][3],
                  const std::vector<float>& local, const morph::Model& mesh,
                  const morph::Surface& surface, Indices& indices) {
  const Q3OwnCut& c = on.cut;
  for (uint32_t t = 0; t + 2 < surface.index_count; t += 3) {
    bool over = false;
    float middle[3] = {0, 0, 0};
    for (uint32_t k = 0; k < 3; ++k) {
      const size_t v = size_t(mesh.indices[surface.first_index + t + k]);
      float w[3];
      for (int a = 0; a < 3; ++a) {
        w[a] = on.place.origin[size_t(a)];
        for (int b = 0; b < 3; ++b) w[a] += local[v * 3 + size_t(b)] * axis[b][a];
        middle[a] += w[a] / 3;
      }
      over = over || w[2] > c.neck_z;
    }
    const float ahead = (middle[0] - c.at[0]) * c.forward[0] + (middle[1] - c.at[1]) * c.forward[1];
    if (over || (ahead > c.ahead && middle[2] > c.over_z))
      indices[t + 1] = indices[t + 2] = indices[t];
  }
}

}  // namespace

void add_q3_model(Q3MeshList& list, const brush::LightGrid& grid, const ba::MaterialLook& look,
                  const Q3ModelOnFrame& on) {
  if (on.model == nullptr || on.model->levels.empty()) return;
  const auto levels = int(on.model->levels.size());
  const bool given = on.positions != nullptr && on.directions != nullptr;
  const size_t level = given ? 0
                             : size_t(on.level < 0         ? 0
                                      : on.level >= levels ? levels - 1
                                                           : on.level);
  const morph::Model& mesh = on.model->levels[level];
  // The frames are the full model's own, or neither.
  const auto frames = int(on.model->levels[0].frames.size());
  int before = on.before, frame = on.frame;
  if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
  // Played on the GPU when every surface of its level is kept there: only its places are made
  // here, for what the CPU does with it (its shadow).
  const std::vector<int32_t>* played = nullptr;
  // A cut model is blended here: its triangles over the cut are left out of its own indices.
  if (!given && !on.cut.on && on.look != nullptr && level < on.look->morphs.size()) {
    played = &on.look->morphs[level];
    if (played->size() != mesh.surfaces.size() ||
        std::find(played->begin(), played->end(), -1) != played->end()) {
      played = nullptr;
    }
  }
  if (given) {
    const size_t n = size_t(mesh.vertex_count()) * 3;
    list.scratch.positions.assign(on.positions, on.positions + n);
    list.scratch.directions.assign(on.directions, on.directions + n);
  } else if (played != nullptr) {
    blend_places(mesh, before, frame, on.back, list.scratch.positions);
  } else {
    morph::blend_frames(mesh, before, frame, on.back, &list.scratch);
  }
  const morph::Blended& blended = list.scratch;

  float axis[3][3];
  ba::PlacedMesh placed;
  for (int a = 0; a < 3; ++a) {
    placed.place.origin[a] = on.place.origin[size_t(a)];
    for (int k = 0; k < 3; ++k) {
      axis[a][k] = placed.place.axis[a][k] = on.place.axis[size_t(a)][size_t(k)];
    }
  }
  const ba::EntityLight light = ba::entity_light(grid, look, on.lit_at.data(), axis, list.lights);
  for (int c = 0; c < 4; ++c) placed.colour[c] = on.colour[c];
  placed.clock_from = on.clock_from;
  placed.shown = on.shown;
  if (!list.fogs.empty() && frames > 0) {
    // The ball of the frame it is coming to, at the model's place and not turned with it.
    const morph::Frame& ball = on.model->levels[0].frames[size_t(frame)];
    const float middle[3] = {on.place.origin[0] + ball.middle[0],
                             on.place.origin[1] + ball.middle[1],
                             on.place.origin[2] + ball.middle[2]};
    placed.fog = ba::fog_around(list.fogs, middle, ball.radius);
  }

  for (size_t s = 0; s < mesh.surfaces.size(); ++s) {
    const morph::Surface& surface = mesh.surfaces[s];
    uint32_t material = kQ3NoMaterial;
    if (on.material >= 0) {
      material = uint32_t(on.material);
    } else if (on.look != nullptr && level < on.look->rows.size() &&
               s < on.look->rows[level].size()) {
      material = on.look->rows[level][s];
    }
    const size_t last = size_t(surface.first_vertex) + surface.vertex_count;
    if (material == kQ3NoMaterial || last * 3 > blended.positions.size() ||
        last * 2 > mesh.st.size() ||
        size_t(surface.first_index) + surface.index_count > mesh.indices.size()) {
      continue;
    }
    placed.material = material;
    if (played != nullptr) {
      placed.morph = {(*played)[s], before, frame, on.back};
      placed.light = light;
    }
    const Q3MeshList::Open open = list.add(placed, surface.vertex_count, surface.index_count);
    if (played != nullptr) {
      for (uint32_t i = 0; i < surface.vertex_count; ++i) {
        const size_t v = size_t(surface.first_vertex) + i;
        std::copy_n(&blended.positions[v * 3], 3, open.vertices[i].pos);
      }
    }
    for (uint32_t i = 0; i < surface.vertex_count && played == nullptr; ++i) {
      const size_t v = size_t(surface.first_vertex) + i;
      ba::SceneVertex& out = open.vertices[i];
      for (int k = 0; k < 3; ++k) {
        out.pos[k] = blended.positions[v * 3 + size_t(k)];
        out.nrm[k] = blended.directions[v * 3 + size_t(k)];
      }
      out.st[0] = mesh.st[v * 2];
      out.st[1] = mesh.st[v * 2 + 1];
      out.lm[0] = out.lm[1] = 0;
      ba::lit_colour(light, out.nrm, out.rgba);
    }
    for (uint32_t i = 0; i < surface.index_count; ++i) {
      open.indices[i] = mesh.indices[surface.first_index + i] - surface.first_vertex;
    }
    if (on.cut.on) cut_own_body(on, axis, blended.positions, mesh, surface, open.indices);
  }
}

int q3_detail_level(const content::Q3Model& model, int frame, const std::array<float, 3>& origin,
                    const ba::SceneEye& eye, float fov_y, float scale, int bias) {
  const auto levels = int(model.levels.size());
  if (levels < 2) return 0;
  const std::vector<morph::Frame>& frames = model.levels[0].frames;
  if (frame < 0 || size_t(frame) >= frames.size()) frame = 0;
  if (frames.empty()) return 0;
  // How far ahead of the eye it stands, as two measures along the eye's way taken apart.
  const float eye_along =
      eye.ahead[0] * eye.at[0] + eye.ahead[1] * eye.at[1] + eye.ahead[2] * eye.at[2];
  const float ahead =
      eye.ahead[0] * origin[0] + eye.ahead[1] * origin[1] + eye.ahead[2] * origin[2] - eye_along;
  // The view's near distance over half its near height, from its upright field of view.
  constexpr float kNear = 4;
  const float top = float(double(kNear) * std::tan(double(fov_y) * std::numbers::pi / 360.0));
  const float upright = 2 * kNear / (top + top);
  return morph::detail_level(levels, morph::frame_reach(frames[size_t(frame)]), ahead, upright,
                             scale, bias);
}

void add_q3_model_by_eye(Q3MeshList& list, const brush::LightGrid& grid,
                         const ba::MaterialLook& look, Q3ModelOnFrame on, const Q3FrameEyes& eyes) {
  if (on.model == nullptr) return;
  if (on.positions != nullptr) {
    add_q3_model(list, grid, look, on);  // given at the full level of detail, in every view
    return;
  }
  const int own_level = q3_detail_level(*on.model, on.frame, on.place.origin, eyes.eye, eyes.fov_y,
                                        look.lod_scale, look.lod_bias);
  const int far_level = eyes.through == nullptr
                            ? own_level
                            : q3_detail_level(*on.model, on.frame, on.place.origin, *eyes.through,
                                              eyes.fov_y, look.lod_scale, look.lod_bias);
  // Only the view through the portal shows it, or both and they agree, or each its own.
  const bool both = on.shown == 0 && far_level != own_level;
  on.level = on.shown == 2 ? far_level : own_level;
  if (both) on.shown = 1;
  add_q3_model(list, grid, look, on);
  if (both) {
    on.level = far_level;
    on.shown = 2;
    add_q3_model(list, grid, look, on);
  }
}

Q3FigureLook q3_figure_look(ba::MaterialScene& scene, const brush::MaterialBook& book,
                            const ba::PictureSource& pictures,
                            const content::Q3FigureFiles& figure) {
  Q3FigureLook look;
  look.legs = q3_model_look(scene, book, pictures, figure.legs, &figure.legs_skin);
  look.torso = q3_model_look(scene, book, pictures, figure.torso, &figure.torso_skin);
  look.head = q3_model_look(scene, book, pictures, figure.head, &figure.head_skin);
  return look;
}

Q3FigurePlaces add_q3_figure(Q3MeshList& list, const brush::LightGrid& grid,
                             const ba::MaterialLook& look, const content::Q3FigureFiles& figure,
                             const Q3FigureLook& figure_look, const Q3FigurePose& pose,
                             const std::array<float, 3>& origin, const Q3FigureOnFrame& on) {
  Q3FigurePlaces at;
  if (figure.legs.levels.empty() || figure.torso.levels.empty() || figure.head.levels.empty()) {
    return at;
  }
  at = q3_place_figure(pose, figure.legs.levels[0], figure.torso.levels[0], origin);
  struct Part {
    const content::Q3Model* model;
    const Q3ModelLook* look;
    const morph::TagPose* place;
    int before, frame;
    float back;
  };
  const Part parts[3] = {{&figure.legs, &figure_look.legs, &at.legs, pose.legs_before,
                          pose.legs_frame, pose.legs_back},
                         {&figure.torso, &figure_look.torso, &at.torso, pose.torso_before,
                          pose.torso_frame, pose.torso_back},
                         {&figure.head, &figure_look.head, &at.head, 0, 0, 0}};
  const bool limp = !on.limp_positions.empty();
  size_t first = 0;  // the part's first vertex of the limp body's
  for (const Part& part : parts) {
    if (on.headless && part.model == &figure.head) break;  // the head is the last part
    Q3ModelOnFrame model;
    if (limp) {
      const size_t n = size_t(part.model->levels[0].vertex_count()) * 3;
      if (first + n > on.limp_positions.size() || first + n > on.limp_directions.size()) break;
      model.positions = on.limp_positions.data() + first;
      model.directions = on.limp_directions.data() + first;
      first += n;
    }
    model.model = part.model;
    model.look = part.look;
    model.before = part.before;
    model.frame = part.frame;
    model.back = part.back;
    model.place = limp ? morph::TagPose{} : *part.place;  // a limp body's vertices are the world's
    model.lit_at = origin;
    model.shown = on.shown;
    model.clock_from = on.clock_from;
    model.material = on.material;
    model.cut = on.cut;
    add_q3_model_by_eye(list, grid, look, model, on);
    if (on.material >= 0) continue;
    for (const int32_t shell : {on.shell, on.more_shells[0], on.more_shells[1]}) {
      if (shell < 0) continue;
      model.material = shell;
      add_q3_model_by_eye(list, grid, look, model, on);
    }
  }
  return at;
}

void q3_figure_points(const content::Q3FigureFiles& figure, const Q3FigurePose& pose,
                      const std::array<float, 3>& origin, std::vector<float>& positions,
                      std::vector<uint32_t>& tris, morph::Blended& scratch) {
  positions.clear();
  tris.clear();
  if (figure.legs.levels.empty() || figure.torso.levels.empty() || figure.head.levels.empty()) {
    return;
  }
  const Q3FigurePlaces at =
      q3_place_figure(pose, figure.legs.levels[0], figure.torso.levels[0], origin);
  struct Part {
    const morph::Model* mesh;
    const morph::TagPose* place;
    int before, frame;
    float back;
  };
  const Part parts[3] = {
      {&figure.legs.levels[0], &at.legs, pose.legs_before, pose.legs_frame, pose.legs_back},
      {&figure.torso.levels[0], &at.torso, pose.torso_before, pose.torso_frame, pose.torso_back},
      {&figure.head.levels[0], &at.head, 0, 0, 0}};
  for (const Part& part : parts) {
    const morph::Model& mesh = *part.mesh;
    const auto frames = int(mesh.frames.size());
    int before = part.before, frame = part.frame;
    if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
    morph::blend_frames(mesh, before, frame, part.back, &scratch);
    const uint32_t base = uint32_t(positions.size() / 3);
    const uint32_t n = mesh.vertex_count();
    if (scratch.positions.size() < size_t(n) * 3) return;
    for (uint32_t v = 0; v < n; ++v) {
      const float* p = &scratch.positions[size_t(v) * 3];
      for (int k = 0; k < 3; ++k) {
        positions.push_back(part.place->origin[size_t(k)] + p[0] * part.place->axis[0][size_t(k)] +
                            p[1] * part.place->axis[1][size_t(k)] +
                            p[2] * part.place->axis[2][size_t(k)]);
      }
    }
    for (const uint32_t i : mesh.indices) tris.push_back(base + i);
  }
}

}  // namespace ge::classic::app
