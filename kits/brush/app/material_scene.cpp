// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 map as its materials draw it (material_scene.hpp): the scene built (pictures keyed and
// kept, the surfaces grouped into runs in drawing order, sprites, portals, patches' colours), and
// an entity's material added.
//
// ge:summary Builds the classic picture's scene of a 46 map: pictures, runs, sprites, portals
// ge:keywords material scene material-scene build_material_scene runs sort add_entity_material
// ge:keywords picture-key portal sprite-faces patch-colours fog_around q3
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_scene.hpp"

#include "brush/app/material_scene_internal.hpp"

namespace ge::brush::app {

using namespace detail::material_scene;

namespace detail::material_scene {

std::string picture_key(std::string_view name, bool mipmaps, bool picmip, bool clamp) {
  std::string key(name);
  key += mipmaps ? "|m" : "|-";
  key += picmip ? "p" : "-";
  key += clamp ? "c" : "-";
  return key;
}

// A material cut down to the drawn stages `kept` marks, a bit a stage. A first stage that goes
// takes the two-layer join with it.
void keep_stages(Material& m, uint32_t kept) {
  std::vector<Stage> left;
  const int drawn = m.drawn();
  for (int i = 0; i < drawn; ++i) {
    if (i < 32 && (kept >> i & 1u) != 0) left.push_back(std::move(m.stages[size_t(i)]));
  }
  if ((kept & 1u) == 0) m.combine = Combine::none;
  m.stages = std::move(left);
  m.passes = int(m.stages.size());
}

struct Builder {
  const MaterialBook& book;
  const PictureSource& source;
  MaterialScene& scene;
  std::unordered_map<std::string, std::optional<assets::Image>> files;  // by name as asked
  std::unordered_map<std::string, uint32_t> prepared;                   // name and flags to a row
  std::map<std::pair<uint32_t, Lit>, uint32_t> materials;               // texture, how it is lit

  const assets::Image* file(std::string_view name) {
    const std::string key(name);
    auto it = files.find(key);
    if (it == files.end()) {
      assets::Image img;
      const bool ok = source && source(name, &img) && img.width > 0 && img.height > 0 &&
                      img.rgba.size() >= size_t(img.width) * size_t(img.height) * 4;
      it = files.emplace(key, ok ? std::optional<assets::Image>(std::move(img)) : std::nullopt)
               .first;
    }
    std::optional<assets::Image>& kept = it->second;
    if (!kept.has_value()) return nullptr;
    return &kept.value();
  }

  // A video's row: its first frame as the source gives it, clamped, with no smaller levels.
  uint32_t video(const std::string& name) {
    for (const SceneVideo& v : scene.videos)
      if (v.name == name) return v.picture;
    assets::Image first;
    if (!source || !source(name, &first)) return kWhitePicture;
    ScenePicture made = prepare_picture(first, false, false, scene.look);
    if (made.levels.empty()) return kWhitePicture;
    made.name = name;
    made.clamp = true;
    const auto row = uint32_t(scene.pictures.size());
    scene.pictures.push_back(std::move(made));
    scene.videos.push_back({name, row});
    return row;
  }

  uint32_t picture(const Picture& p) {
    switch (p.kind) {
      case PictureKind::white:
      case PictureKind::dynamic_light:  // white until the renderer draws a light's falloff
        return kWhitePicture;
      case PictureKind::video:  // its frames are the game's to hand in; white when it has none
        return video(p.name);
      case PictureKind::lightmap:
        return kRunLightmap;
      case PictureKind::stand_in:
        return kStandInPicture;
      case PictureKind::file:
        break;
    }
    std::string key = picture_key(p.name, p.mipmaps, p.picmip, p.clamp);
    if (const auto it = prepared.find(key); it != prepared.end()) return it->second;
    uint32_t row = kStandInPicture;
    if (const assets::Image* img = file(p.name)) {
      ScenePicture made = prepare_picture(*img, p.mipmaps, p.picmip, scene.look);
      made.name = p.name;
      made.clamp = p.clamp;
      made.picmip = p.picmip;
      row = uint32_t(scene.pictures.size());
      scene.pictures.push_back(std::move(made));
      // Prepared, it is seldom asked for again (another wrap or detail reads it anew): a figure's
      // upscaled picture held twice through the build is megabytes.
      files.erase(p.name);
    } else {
      ++scene.missing_pictures;
    }
    prepared.emplace(std::move(key), row);
    return row;
  }

  // The map's texture `texture`, named `name`, lit as `lit`: a row of the scene's materials.
  // `kept`: its stages the scene draws, a bit a stage.
  uint32_t material(uint32_t texture, const std::string& name, Lit lit, uint32_t kept = ~0u) {
    const auto key = std::make_pair(texture, lit);
    if (const auto it = materials.find(key); it != materials.end()) return it->second;
    const auto row = uint32_t(scene.materials.size());
    scene.materials.push_back(made_for(name, lit, Unread::stand_in, kept));
    materials.emplace(key, row);
    return row;
  }

  // The material `name` is drawn by, lit as `lit` when no script defines it, with its pictures.
  SceneMaterial made_for(const std::string& name, Lit lit, Unread unread = Unread::stand_in,
                         uint32_t kept = ~0u) {
    SceneMaterial made;
    const Material* scripted = book.find(name);
    const Material* part = scripted != nullptr && scripted->refused() && unread == Unread::part_read
                               ? book.find_part_read(name)
                               : nullptr;
    if (part != nullptr || (scripted != nullptr && !scripted->refused())) {
      made.material = part != nullptr ? *part : *scripted;
      ++scene.scripted;
    } else {
      std::optional<Material> plain;
      if (scripted == nullptr && !name.empty()) {
        MaterialFiles has;
        has.has_picture = [this](std::string_view n) { return file(n) != nullptr; };
        MaterialOptions joined;
        joined.merge_add = false;
        plain = plain_material(name, lit, true, has, joined);
      }
      if (plain)
        ++scene.plain;
      else
        ++scene.stand_ins;
      made.material = plain ? std::move(*plain) : default_material();
    }
    // Folded to one stage lit by the vertices: a thing has none stored, so the light grid.
    if (made.material.vertex_lit && lit == Lit::by_light_grid && !made.material.stages.empty())
      made.material.stages[0].colour = ColourFrom::diffuse_light;
    if (kept != ~0u) keep_stages(made.material, kept);
    const int drawn = made.material.drawn();
    made.pictures.resize(size_t(drawn));
    for (int s = 0; s < drawn; ++s) {
      const Stage& stage = made.material.stages[size_t(s)];
      for (size_t l = 0; l < 2; ++l) {
        for (const Picture& p : stage.layers[l].frames) {
          made.pictures[size_t(s)][l].push_back(picture(p));
        }
      }
    }
    if (made.material.sky && !made.material.sky_outer.empty()) {
      // The box's pictures in face order: toward +x the "rt" side, −x "lf", +y "bk", −y "ft".
      constexpr int kSide[6] = {0, 2, 1, 3, 4, 5};
      for (size_t face = 0; face < 6; ++face) {
        Picture side;
        side.name = sky_side(made.material.sky_outer, kSide[face]);
        side.clamp = true;
        made.sky_pictures[face] = picture(side);
      }
      made.sky_box = made.sky_pictures[0] != kStandInPicture;
    }
    return made;
  }
};

// The materials the scene's skies draw their suns with, a name once, after the map's own. One with
// nothing to show leaves its sky without a sun. The build's counts stay the map's.
void add_suns(Builder& b) {
  MaterialScene& scene = b.scene;
  const uint32_t counts[4] = {scene.missing_pictures, scene.scripted, scene.plain, scene.stand_ins};
  std::map<std::string, int32_t> made;
  for (size_t i = 0, end = scene.materials.size(); i < end; ++i) {
    const Material& sky = scene.materials[i].material;
    if (!sky.sky || !sky.sun.set || sky.sun_material.empty()) continue;
    const std::string name = material_key(sky.sun_material);
    auto it = made.find(name);
    if (it == made.end()) {
      SceneMaterial sun = b.made_for(name, Lit::by_vertex);
      const bool shows = !sun.material.sky && !sun.pictures.empty() &&
                         sun.pictures[0][0] != std::vector<uint32_t>{kStandInPicture};
      it = made.emplace(name, shows ? int32_t(scene.materials.size()) : -1).first;
      if (shows) scene.materials.push_back(std::move(sun));
    }
    scene.materials[i].sun = it->second;
  }
  scene.missing_pictures = counts[0];
  scene.scripted = counts[1];
  scene.plain = counts[2];
  scene.stand_ins = counts[3];
}

ScenePicture flat_picture(uint32_t side, uint8_t value) {
  ScenePicture p;
  p.width = p.height = side;
  p.levels.emplace_back(size_t(side) * side * 4, value);
  return p;
}

// The picture drawn for a missing one: dark grey with a white rim, its levels made as any
// picture's.
ScenePicture stand_in_picture(const MaterialLook& look) {
  assets::Image img;
  img.width = img.height = 16;
  img.rgba.assign(size_t{16} * 16 * 4, 32);
  for (size_t y = 0; y < 16; ++y) {
    for (size_t x = 0; x < 16; ++x) {
      if (x == 0 || y == 0 || x == 15 || y == 15) {
        std::memset(&img.rgba[(y * 16 + x) * 4], 255, 4);
      }
    }
  }
  return prepare_picture(img, true, false, look);
}

// The fog picture: every texel white, its alpha the fog's cover at the texel's middle.
ScenePicture fog_picture() {
  constexpr uint32_t kWide = 256, kTall = 32;
  ScenePicture p;
  p.width = kWide;
  p.height = kTall;
  p.clamp = true;
  Texels texels(size_t(kWide) * kTall * 4, 255);
  for (uint32_t y = 0; y < kTall; ++y) {
    for (uint32_t x = 0; x < kWide; ++x) {
      const float cover =
          fog_factor((float(x) + 0.5f) / float(kWide), (float(y) + 0.5f) / float(kTall));
      texels[(size_t(y) * kWide + x) * 4 + 3] = uint8_t(255.0f * cover);
    }
  }
  p.levels.push_back(std::move(texels));
  return p;
}

// A material's deforms a vertex shader applies, at `seconds`: the first three words count,
// whatever they are.

}  // namespace detail::material_scene

namespace detail::material_scene {

void sprite_faces(const Map& map, const Surface& s, std::vector<SceneQuad>* out) {
  if (s.count == 0) return;
  uint32_t low = ~0u, high = 0;
  for (uint32_t i = 0; i < s.count; ++i) {
    low = std::min(low, map.indices[s.first + i]);
    high = std::max(high, map.indices[s.first + i]);
  }
  const uint32_t faces = (high - low + 1) / 4;
  for (uint32_t f = 0; f < faces; ++f) {
    SceneQuad quad;
    quad.vertex = low + f * 4;
    for (uint32_t k = 0; k < 6 && f * 6 + k < s.count; ++k) {
      // A triangle turned round when read has its last two corners swapped back.
      const uint32_t in_triangle = k % 3;
      const uint32_t at = !s.turned || in_triangle == 0 ? k : k + 3 - 2 * in_triangle;
      const uint32_t corner = map.indices[s.first + f * 6 + at] - quad.vertex;
      quad.order[k] = uint8_t(std::min(corner, 255u));
    }
    out->push_back(quad);
  }
}

}  // namespace detail::material_scene

namespace detail::material_scene {

// The plane of a portal surface: a flat face's own normal through its first vertex, or the plane
// through the first triangle the file names (a turned triangle's last two corners swapped back).
ScenePortal portal_of(const Map& map, const Surface& s) {
  ScenePortal portal;
  portal.count = s.count;
  const uint32_t* corner = &map.indices[s.first];
  const float* on = map.vertices[*std::min_element(corner, corner + s.count)].pos;
  std::copy_n(s.normal, 3, portal.plane);
  if (std::all_of(s.normal, s.normal + 3, [](float n) { return n == 0; })) {
    // No stored normal: the plane of the first triangle as the file winds it.
    on = map.vertices[corner[0]].pos;
    double edge[2][3], normal[3];
    for (int e = 0; e < 2; ++e) {
      const float* to = map.vertices[corner[(e == 0) == s.turned ? 1 : 2]].pos;
      for (int k = 0; k < 3; ++k) edge[e][k] = double(to[k]) - on[k];
    }
    square_to(edge[0], edge[1], normal);
    // Brought to a reach of one (a triangle with no area keeps its zeros).
    const double reach = reach_of(normal);
    for (int k = 0; k < 3; ++k) portal.plane[k] = float(reach > 0 ? normal[k] / reach : normal[k]);
  }
  portal.plane[3] = on[0] * portal.plane[0] + on[1] * portal.plane[1] + on[2] * portal.plane[2];
  double sum[3] = {};
  for (uint32_t i = 0; i < s.count; ++i) {
    for (int k = 0; k < 3; ++k) sum[k] += map.vertices[corner[i]].pos[k];
  }
  for (int k = 0; k < 3; ++k) portal.middle[k] = float(sum[k] / s.count);
  return portal;
}

// Every patch's grid colours, blended from its control points' lifted colours as the grids were
// cut and, where the map's grids hold the lines that close a seam, as those lines were put in.
void patch_colours(const Map& map, std::vector<SceneVertex>* vertices) {
  std::vector<PatchMesh> meshes(map.patch_grids.size());
  std::vector<uint8_t> control;
  bool closed = false;
  for (size_t p = 0; p < meshes.size(); ++p) {
    const PatchGrid& g = map.patch_grids[p];
    const size_t points = size_t(g.width) * g.height;
    if (size_t(g.first_vertex) + points > vertices->size()) continue;
    control.resize(points * 4);
    for (size_t i = 0; i < points; ++i) {
      std::memcpy(&control[i * 4], (*vertices)[g.first_vertex + i].rgba, 4);
    }
    // The error the grid was cut with shows in nothing the map keeps; try the default's.
    const std::span<const Vertex> pts(&map.vertices[g.first_vertex], points);
    if (!build_patch_mesh(pts, control, g.width, g.height, 4.0f, &meshes[p])) meshes[p] = {};
    closed = closed || meshes[p].cols != g.cols || meshes[p].rows != g.rows;
  }
  if (closed) close_patch_seams(meshes, map.patch_grids);
  for (size_t p = 0; p < meshes.size(); ++p) {
    const PatchGrid& g = map.patch_grids[p];
    const PatchMesh& mesh = meshes[p];
    const size_t points = size_t(g.cols) * g.rows;
    if (mesh.cols != g.cols || mesh.rows != g.rows || mesh.rgba.size() != points * 4 ||
        size_t(g.mesh_vertex) + points > vertices->size()) {
      continue;
    }
    for (size_t i = 0; i < points; ++i) {
      std::memcpy((*vertices)[g.mesh_vertex + i].rgba, &mesh.rgba[i * 4], 4);
    }
  }
}

}  // namespace detail::material_scene

MaterialScene things_scene(const Map& map, const MaterialLook& look) {
  MaterialScene scene;
  scene.look = look;
  ScenePicture white = flat_picture(8, 255);
  scene.pictures.push_back(std::move(white));
  scene.pictures.push_back(stand_in_picture(look));
  scene.pictures.push_back(fog_picture());
  scene.first_lightmap = uint32_t(scene.pictures.size());
  if (!map.models.empty()) {
    std::memcpy(scene.mins, map.models[0].mins, sizeof scene.mins);
    std::memcpy(scene.maxs, map.models[0].maxs, sizeof scene.maxs);
  }
  return scene;
}

bool build_material_scene(const Map& map, const MaterialBook& book, const PictureSource& pictures,
                          const MaterialLook& look, MaterialScene* out, std::string* why,
                          std::span<const uint32_t> only) {
  *out = {};
  if (map.family != Family::v46) {
    if (why != nullptr) {
      *why = std::string("a ") + family_name(map.family) +
             " map has no materials; next: draw it with brush/app/bsp_draw.hpp";
    }
    return false;
  }
  MaterialScene& scene = *out;
  scene = things_scene(map, look);
  for (const Lightmap& page : map.lightmaps) {
    if (look.vertex_light) break;  // never drawn: every surface is lit by its vertices
    ScenePicture p;
    p.width = page.width;
    p.height = page.height;
    p.clamp = true;
    Texels texels(size_t(page.width) * page.height * 4, 255);
    for (size_t i = 0; i < size_t(page.width) * page.height; ++i) {
      lift_light(&map.light_rgb[page.offset + i * 3], look.light_bits, &texels[i * 4]);
      if (look.grey_light) grey_light(&texels[i * 4]);
    }
    p.levels.push_back(std::move(texels));
    scene.pictures.push_back(std::move(p));
  }

  const bool coloured = map.vertex_rgba.size() == map.vertices.size() * 4;
  scene.vertices.resize(map.vertices.size());
  for (size_t i = 0; i < map.vertices.size(); ++i) {
    const Vertex& v = map.vertices[i];
    SceneVertex& to = scene.vertices[i];
    std::memcpy(to.pos, v.pos, sizeof to.pos);
    std::memcpy(to.st, v.st, sizeof to.st);
    std::memcpy(to.lm, v.lm, sizeof to.lm);
    std::memcpy(to.nrm, v.nrm, sizeof to.nrm);
    std::memset(to.rgba, 255, 4);
    if (coloured) {
      lift_light(&map.vertex_rgba[i * 4], look.light_bits, to.rgba);
      if (look.grey_light) grey_light(to.rgba);
      to.rgba[3] = map.vertex_rgba[i * 4 + 3];
    }
  }
  if (coloured) patch_colours(map, &scene.vertices);

  // Every surface's model, then the runs: surfaces of one texture, page, fog and model.
  std::vector<int32_t> model_of(map.surfaces.size(), -1);
  for (size_t m = 0; m < map.models.size(); ++m) {
    const Model& model = map.models[m];
    for (uint32_t s = 0; s < model.surface_count; ++s) {
      model_of[model.first_surface + s] = int32_t(m);
    }
  }
  Builder b{book, pictures, scene, {}, {}, {}};
  struct Key {
    float sort;
    uint32_t first_use;  // of the texture and page pair, among all the map's surfaces
    uint32_t model;
    int32_t fog;
    uint32_t material;
    int32_t lightmap;
    bool operator<(const Key& o) const {
      return std::tie(sort, first_use, model, fog) < std::tie(o.sort, o.first_use, o.model, o.fog);
    }
  };
  std::map<std::pair<uint32_t, int32_t>, uint32_t> first_use;
  std::map<Key, std::vector<uint32_t>> grouped;
  for (size_t i = 0; i < map.surfaces.size(); ++i) {
    const Surface& s = map.surfaces[i];
    if (model_of[i] < 0 || s.count == 0) continue;
    if ((map.textures[s.texture].flags & kNeverDrawn) != 0) {
      ++scene.hidden_surfaces;
      continue;
    }
    // A surface with no stage kept is still drawn where it lies in fog: the fog's own pass.
    const uint32_t kept = s.texture < only.size() ? only[s.texture] : ~0u;
    if (kept == 0 && s.fog < 0) continue;
    // A mesh is lit by its vertices whatever page its face names; a face or a patch by its
    // page, or with none as a thing that moves is: by the light grid.
    const bool mesh = s.kind == SurfaceKind::mesh;
    // Lit by its vertices alone (MaterialLook::vertex_light): every surface of the map is.
    const int32_t page = !mesh && !look.vertex_light && s.lightmap >= 0 ? s.lightmap : -1;
    const Lit lit = mesh || look.vertex_light ? Lit::by_vertex
                    : page >= 0               ? Lit::by_lightmap
                                              : Lit::by_light_grid;
    const uint32_t use =
        first_use.emplace(std::make_pair(s.texture, mesh ? -3 : page), uint32_t(first_use.size()))
            .first->second;
    const uint32_t material = b.material(s.texture, map.textures[s.texture].name, lit, kept);
    if (kept == 0 && scene.materials[material].material.fog_pass == FogPass::none) continue;
    const Key key{
        scene.materials[material].material.sort, use, uint32_t(model_of[i]), s.fog, material, page};
    grouped[key].push_back(uint32_t(i));
  }
  scene.indices.reserve(map.indices.size());
  float last_sort = 0;
  uint32_t last_use = ~0u, order = 0;
  for (const auto& [key, surfaces] : grouped) {
    SceneRun run;
    if (!scene.runs.empty() && (key.sort != last_sort || key.first_use != last_use)) ++order;
    if (scene.order_sorts.size() <= order) scene.order_sorts.resize(size_t(order) + 1, key.sort);
    last_sort = key.sort;
    last_use = key.first_use;
    run.order = order;
    run.material = key.material;
    run.lightmap = key.lightmap;
    run.fog = key.fog;
    run.model = key.model;
    run.first = uint32_t(scene.indices.size());
    // The first sprite deform among the three that count shapes the run's faces.
    const Material& drawn_by = scene.materials[run.material].material;
    for (size_t d = 0; d < drawn_by.deforms.size() && d < 3 && run.sprites == 0; ++d) {
      const DeformKind kind = drawn_by.deforms[d].kind;
      run.sprites = kind == DeformKind::autosprite ? 1 : kind == DeformKind::autosprite2 ? 2 : 0;
    }
    run.first_quad = uint32_t(scene.quads.size());
    run.first_face = uint32_t(scene.faces.size());
    for (const uint32_t i : surfaces) {
      const Surface& s = map.surfaces[i];
      SceneFace face{uint32_t(scene.indices.size()), s.count, i};
      for (int k = 0; k < 3; ++k) face.lo[k] = 1e30f, face.hi[k] = -1e30f;
      for (uint32_t n = 0; n < s.count; ++n) {
        const float* at = map.vertices[map.indices[s.first + n]].pos;
        for (int k = 0; k < 3; ++k) {
          face.lo[k] = std::min(face.lo[k], at[k]);
          face.hi[k] = std::max(face.hi[k], at[k]);
        }
      }
      if (s.patch >= 0 && size_t(s.patch) < map.patch_grids.size() && run.sprites == 0) {
        const PatchGrid& g = map.patch_grids[size_t(s.patch)];
        ScenePatch patch{g.mesh_vertex, g.cols, g.rows, uint32_t(scene.patch_fine.size())};
        std::copy_n(g.lod_centre, 3, patch.centre);
        patch.radius = g.lod_radius;
        if (size_t(g.fine) + g.cols <= map.patch_fine.size()) {
          scene.patch_fine.insert(scene.patch_fine.end(), map.patch_fine.begin() + g.fine,
                                  map.patch_fine.begin() + g.fine + g.cols);
          face.patch = int32_t(scene.patches.size());
          scene.patches.push_back(patch);
        }
      }
      scene.faces.push_back(face);
      scene.indices.insert(scene.indices.end(), map.indices.begin() + s.first,
                           map.indices.begin() + s.first + s.count);
      if (run.sprites != 0) sprite_faces(map, s, &scene.quads);
      if (drawn_by.sort == sort_class::kPortal && run.model == 0 && s.count >= 3) {
        ScenePortal portal = portal_of(map, s);
        portal.first = uint32_t(scene.indices.size()) - s.count;
        portal.surface = i;
        portal.range = drawn_by.portal_range;
        portal.material = run.material;
        scene.portals.push_back(portal);
      }
    }
    run.quad_count = uint32_t(scene.quads.size()) - run.first_quad;
    run.face_count = uint32_t(scene.faces.size()) - run.first_face;
    run.count = uint32_t(scene.indices.size()) - run.first;
    scene.runs.push_back(run);
  }
  for (const Fog& from : map.fogs) {
    SceneFog fog;
    float depth = 0;
    if (const Material* m = book.find(from.material); m != nullptr && !m->refused()) {
      for (int k = 0; k < 3; ++k) {
        fog.colour[k] = float(uint8_t(int(m->fog_colour[k] * look.light_scale * 255.0f)));
      }
      depth = m->fog_depth;
    }
    fog.scale = 1.0f / (std::max(depth, 1.0f) * 8.0f);
    if (from.plane >= 0 && size_t(from.plane) < map.planes.size()) {
      // The fog lies behind its surface's plane: depth under it counts up from there.
      const Plane& top = map.planes[size_t(from.plane)];
      fog.has_surface = true;
      for (int k = 0; k < 3; ++k) fog.surface[k] = -top.n[k];
      fog.surface[3] = top.d;
    }
    scene.fogs.push_back(fog);
  }
  add_suns(b);
  return true;
}

int32_t fog_around(std::span<const Fog> fogs, const float middle[3], float radius) {
  for (size_t f = 0; f < fogs.size(); ++f) {
    const Fog& fog = fogs[f];
    bool apart = false;
    for (int a = 0; a < 3 && !apart; ++a) {
      apart = middle[a] - radius >= fog.maxs[a] || middle[a] + radius <= fog.mins[a];
    }
    if (!apart) return int32_t(f);
  }
  return -1;
}

uint32_t add_entity_material(MaterialScene& scene, const MaterialBook& book,
                             const PictureSource& pictures, std::string_view name, Unread unread) {
  // A name asked for both ways is two rows: a newline, which no name holds, tells them apart.
  const std::string key = material_key(name) + (unread == Unread::part_read ? "\n" : "");
  for (const auto& [known, row] : scene.entity_materials) {
    if (known == key) return row;
  }
  // The pictures the scene holds already are found again by what was asked of them.
  Builder b{book, pictures, scene, {}, {}, {}};
  for (size_t i = 0; i < scene.pictures.size(); ++i) {
    const ScenePicture& p = scene.pictures[i];
    if (!p.name.empty()) {
      b.prepared.emplace(picture_key(p.name, p.mipmaps, p.picmip, p.clamp), uint32_t(i));
    }
  }
  // The build's counts stay the map's own.
  const uint32_t counts[4] = {scene.missing_pictures, scene.scripted, scene.plain, scene.stand_ins};
  const auto row = uint32_t(scene.materials.size());
  scene.materials.push_back(b.made_for(std::string(name), Lit::by_light_grid, unread));
  scene.missing_pictures = counts[0];
  scene.scripted = counts[1];
  scene.plain = counts[2];
  scene.stand_ins = counts[3];
  scene.entity_materials.emplace_back(key, row);
  return row;
}

void free_uploaded(MaterialScene& scene) {
  for (ScenePicture& p : scene.pictures)
    for (std::vector<uint8_t>& level : p.levels) std::vector<uint8_t>().swap(level);
}

uint32_t orders_up_to(const MaterialScene& scene, float sort) {
  uint32_t count = 0;
  for (const float of : scene.order_sorts) count += of <= sort ? 1 : 0;
  return count;
}

}  // namespace ge::brush::app
