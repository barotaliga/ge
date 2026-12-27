// The BSP renderer's scene (kits/brush/app/draw_data.hpp) with a texture source: a texture
// handed at twice the map's size gets a rectangle twice as large in an atlas of six mips, and its
// faces' texture coordinates are doubled so the picture covers them as the map's own did; one at
// a size that is no multiple keeps the map's own; and with no source the atlas is as before.
// A replaced texture's relief lands in the surface atlas at its rectangle and mips, flat elsewhere.
// A light is seen by its fire, its globe or a glowing face within kFixtureM; a fill light is not.
// A `.lit` file colours the map's light (and the lightmap atlas); one from another build is
// refused. A plain face the light never reached is dark on a Quake map, lit full on a 38 map.
// The palette indices sit beside the colours while every texture is the map's own, and a
// colormap's rows are resolved through the palette (the classic software look).
// A 46 map's coordinates become texels by its pictures' sizes, its light pages go into the
// atlas lifted, a face lit by its vertices reads a block of luxels a triangle whose corners are
// its vertices' colours, and a picture's marks hide a face or make it a window. A texture's
// alternate cycle sits after its main frames, named by a head before them. A pad teleporter
// gets a column of teleporter faces of its own, apart from the map's faces.
//
// ge:summary Tests the BSP scene's texture source: upscaled textures, their rects, st and mips
// ge:keywords test brush scene load_scene texture-source upscaled atlas mips st rect lit
// ge:keywords surface-atlas relief seen-lights fill-light fixture palette-indices colormap
// ge:keywords v46 light-page vertex-light luxel-block light-lift face-marks alternate-cycle
// ge:keywords misc_teleporter column_vertices pad-column flame_fires fire-faces
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "brush/app/bsp_cull.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/pictures.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace ba = ge::brush::app;

namespace {

ba::Pack fixture_pack() {
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &map, &error),
            error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(map.size())});
  return pack;
}

std::vector<uint8_t> grey_palette() {
  std::vector<uint8_t> p(768);
  for (size_t i = 0; i < p.size(); i++) p[i] = uint8_t(i / 3);
  return p;
}

}  // namespace

TEST(an_upscaled_texture_gets_a_larger_rect_and_scaled_coordinates) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  CHECK(own.textures.mips == 4 && own.textures.levels.size() == 4);
  CHECK(!own.map.textures.empty() && !own.vertices.empty());

  // Every texture but the first handed back at twice its size.
  struct Twice {
    std::string skip;
    static bool replace(void* user, std::string_view name, uint32_t w, uint32_t h,
                        std::span<const uint8_t>, std::span<const uint8_t>,
                        std::vector<uint8_t>* rgba) {
      if (name == static_cast<Twice*>(user)->skip) return false;
      rgba->assign(size_t(w) * 2 * h * 2 * 4, 77);
      return true;
    }
  } twice{own.map.textures[0].name};
  ba::Scene big;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &big, &error, {&Twice::replace, &twice}),
            error);
  CHECK(big.textures.mips == 6 && big.textures.levels.size() == 6);
  CHECK(big.vertices.size() == own.vertices.size());
  int doubled = 0;
  for (size_t i = 0; i < own.vertices.size(); i++) {
    const ba::DrawVertex& a = own.vertices[i];
    const ba::DrawVertex& b = big.vertices[i];
    if (b.rect[2] != 2 * a.rect[2]) {
      CHECK(b.rect[2] == a.rect[2] && b.st[0] == a.st[0]);
      continue;
    }
    CHECK(b.rect[3] == 2 * a.rect[3] && b.st[0] == 2 * a.st[0] && b.st[1] == 2 * a.st[1]);
    // The replaced texels where its rect says.
    const size_t at = (size_t(b.rect[1]) * big.textures.width + size_t(b.rect[0])) * 4;
    CHECK(big.textures.levels[0][at] == 77);
    doubled++;
  }
  CHECK(doubled > 0);
}

TEST(a_replaced_textures_relief_lands_in_the_surface_atlas_at_its_rect) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  CHECK(own.surface.levels.empty());  // no source: no relief

  // Every texture twice its size; every one's relief but the first's: a slope to the right.
  struct Relief {
    std::string flat;
    static bool replace(void*, std::string_view, uint32_t w, uint32_t h, std::span<const uint8_t>,
                        std::span<const uint8_t>, std::vector<uint8_t>* rgba) {
      rgba->assign(size_t(w) * 2 * h * 2 * 4, 77);
      return true;
    }
    static bool surface(void* user, std::string_view name, uint32_t w, uint32_t h,
                        std::vector<uint8_t>* rgba) {
      if (name == static_cast<Relief*>(user)->flat) return false;
      rgba->resize(size_t(w) * h * 4);
      for (size_t i = 0; i < rgba->size(); i += 4) {
        (*rgba)[i] = 200;
        (*rgba)[i + 1] = 128;
        (*rgba)[i + 2] = 64;
        (*rgba)[i + 3] = 30;
      }
      return true;
    }
  } relief{own.map.textures[0].name};
  ba::TextureSource source{&Relief::replace, &relief, &Relief::surface};
  ba::Scene big;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &big, &error, source), error);
  CHECK(big.surface.width == big.textures.width && big.surface.height == big.textures.height);
  CHECK(big.surface.mips == big.textures.mips && big.surface.levels.size() == big.textures.mips);
  int with = 0, flat = 0;
  for (const ba::DrawVertex& v : big.vertices) {
    for (uint32_t k : {0u, 2u}) {
      const uint32_t w = big.surface.width >> k;
      const size_t at = (size_t(uint32_t(v.rect[1]) >> k) * w + (uint32_t(v.rect[0]) >> k)) * 4;
      const uint8_t* t = &big.surface.levels[k][at];
      const bool sloped = t[0] == 200 && t[1] == 128 && t[2] == 64 && t[3] == 30;
      const bool level =
          t[0] == ba::kFlatSurface[0] && t[2] == ba::kFlatSurface[2] && t[3] == ba::kFlatSurface[3];
      CHECK(sloped || level);
      (sloped ? with : flat)++;
    }
  }
  CHECK(with > 0 && flat > 0);

  // Once on the GPU its pixels are given back, and the scene still says it has a relief.
  const uint32_t width = big.surface.width;
  ba::free_uploaded(big);
  CHECK(big.surface.levels.size() == big.textures.mips && big.surface.width == width);
  for (const ba::Texels& level : big.surface.levels) CHECK(level.capacity() == 0);
  CHECK(big.textures.levels[0].size() == size_t(big.textures.width) * big.textures.height * 4);
}

TEST(a_full_colour_pictures_alpha_and_a_fence_textures_holes_make_the_cover) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  CHECK(own.cover.levels.empty());  // every texel solid: no cover, the shader's stand-in

  // Texture 0 handed as a 100 x 60 picture, its left half see-through: the map's 64 x 64 times 2
  // holds it, so its rect doubles and its cover is 0 on the left, 255 on the right.
  std::vector<ge::brush::MapPicture> pics = ge::brush::read_map_pictures(pack.bytes);
  CHECK(!pics.empty());
  ge::brush::MapPicture& p = pics[0];
  p.rgba_width = 100;
  p.rgba_height = 60;
  p.rgba.resize(size_t{100} * 60 * 4);
  for (uint32_t y = 0; y < 60; ++y)
    for (uint32_t x = 0; x < 100; ++x) {
      uint8_t* t = &p.rgba[(size_t(y) * 100 + x) * 4];
      t[0] = 200, t[1] = 100, t[2] = 50, t[3] = x < 50 ? 0 : 255;
    }
  ba::TextureSource source;
  source.pictures = &pics;
  ba::Scene cut;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &cut, &error, source), error);
  CHECK(cut.cover.levels.size() == cut.textures.levels.size());
  CHECK(cut.cover.levels[0].size() == size_t(cut.cover.width) * cut.cover.height);
  bool seen = false;
  for (size_t i = 0; i < cut.vertices.size() && !seen; ++i) {
    const ba::DrawVertex& v = cut.vertices[i];
    if (v.rect[2] != 128 || v.rect[3] != 128) continue;  // texture 0, doubled
    seen = true;
    const size_t row = size_t(v.rect[1] + 64) * cut.cover.width;
    CHECK(cut.cover.levels[0][row + size_t(v.rect[0]) + 10] == 0);
    CHECK(cut.cover.levels[0][row + size_t(v.rect[0]) + 120] == 255);
    const size_t at = (row + size_t(v.rect[0]) + 120) * 4;
    CHECK(cut.textures.levels[0][at] == 200 && cut.textures.levels[0][at + 3] == 0);  // no glow
  }
  CHECK(seen);
  // The light asks the same holes: the left half open, a step of the map's texels a 64th of it.
  const std::vector<ge::brush::TextureHoles> cuts = ba::texture_holes(cut);
  CHECK(cuts.size() == cut.map.textures.size() && ba::texture_holes(own)[0].picture.stops.empty());
  const ge::bake::Holes& half = cuts[0].picture;
  CHECK(half.width == 128 && half.height == 128 && half.stops.size() == size_t{128} * 128);
  if (half.stops.size() == size_t{128} * 128)
    CHECK(half.stops[10] == 0 && half.stops[120] == 1 && std::fabs(half.open - 0.5f) < 0.02f);
  CHECK(cuts[0].per_st[0] == 1.0f / 64 && cuts[0].per_st[1] == 1.0f / 64);
  // A game whose brightness works on its pictures: their colours lifted, black and white kept.
  source.picture_gamma = 2;
  ba::Scene lifted;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &lifted, &error, source), error);
  CHECK(lifted.cover.levels[0] == cut.cover.levels[0]);
  const auto& was = cut.textures.levels[0];
  const auto& is = lifted.textures.levels[0];
  CHECK(is.size() == was.size());
  bool rose = false;
  for (size_t at = 0; at + 3 < was.size() && is.size() == was.size(); at += 4)
    if (was[at] == 200 && was[at + 1] == 100 && was[at + 2] == 50)
      rose = is[at] > 220 && is[at + 1] > 155 && is[at + 2] > 110 && is[at + 3] == was[at + 3];
  CHECK(rose);

  // A fence texture (a name starting `{`): its index 255 is a hole.
  ge::brush::Fixture fx = ge::brush::sample_fixture();
  for (ge::brush::FixtureRoom& r : fx.rooms) r.floor = "{grate";
  std::vector<uint8_t> map;
  CHECK_MSG(ge::brush::write_bsp(fx, ge::brush::Family::v29, &map, &error), error);
  ba::Pack fence;
  fence.bytes = map;
  fence.files.push_back({"maps/fence.bsp", 0, uint32_t(map.size())});
  std::vector<ge::brush::MapPicture> fp = ge::brush::read_map_pictures(map);
  std::vector<uint8_t> holes(size_t{64} * 64, 3);
  for (size_t t = 0; t < 64; ++t) holes[t] = 255;  // its first row
  size_t grate = fp.size();
  for (size_t i = 0; i < fp.size(); ++i)
    if (fp[i].name == "{grate") grate = i, fp[i].level[0] = holes.data();
  CHECK(grate < fp.size());
  ba::TextureSource fs;
  fs.pictures = &fp;
  ba::Scene fenced;
  CHECK_MSG(ba::load_scene(fence, "maps/fence.bsp", palette, &fenced, &error, fs), error);
  CHECK(!fenced.cover.levels.empty());
  size_t zeros = 0;
  for (uint8_t c : fenced.cover.levels[0]) zeros += c == 0;
  CHECK(zeros == 64);
  size_t worn = 0;
  for (const ge::brush::TextureHoles& h : ba::texture_holes(fenced)) worn += h.picture.open > 0;
  CHECK(worn == 1);
}

TEST(a_full_colour_pictures_enhanced_copy_gives_its_colour_and_relief_by_its_file) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  std::string error;
  // Texture 0 handed as a 64 x 64 picture of its file `pics/wall`, its left half see-through; the
  // enhanced copy is twice its size, all one colour, with a relief.
  std::vector<ge::brush::MapPicture> pics = ge::brush::read_map_pictures(pack.bytes);
  CHECK(!pics.empty());
  ge::brush::MapPicture& p = pics[0];
  p.file = "pics/wall";
  p.rgba_width = p.rgba_height = 64;
  p.rgba.resize(size_t{64} * 64 * 4);
  for (uint32_t y = 0; y < 64; ++y)
    for (uint32_t x = 0; x < 64; ++x) {
      uint8_t* t = &p.rgba[(size_t(y) * 64 + x) * 4];
      t[0] = 200, t[1] = 100, t[2] = 50, t[3] = x < 32 ? 0 : 255;
    }
  struct Copy {
    static bool replace(void*, std::string_view name, uint32_t w, uint32_t h,
                        std::span<const uint8_t>, std::span<const uint8_t>,
                        std::vector<uint8_t>* rgba) {
      if (name != "pics/wall") return false;
      rgba->assign(size_t(w) * 2 * h * 2 * 4, 0);
      for (size_t i = 0; i < rgba->size(); i += 4) (*rgba)[i] = 10, (*rgba)[i + 1] = 220;
      return true;
    }
    static bool surface(void*, std::string_view name, uint32_t w, uint32_t h,
                        std::vector<uint8_t>* rgba) {
      if (name != "pics/wall") return false;
      rgba->assign(size_t(w) * h * 4, 77);
      return true;
    }
  };
  ba::TextureSource source{&Copy::replace, nullptr, &Copy::surface};
  source.pictures = &pics;
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &s, &error, source), error);
  bool seen = false;
  for (size_t i = 0; i < s.vertices.size() && !seen; ++i) {
    const ba::DrawVertex& v = s.vertices[i];
    if (v.rect[2] != 128 || v.rect[3] != 128) continue;  // texture 0, at the copy's size
    seen = true;
    const size_t row = size_t(v.rect[1] + 64) * s.textures.width;
    const size_t right = (row + size_t(v.rect[0]) + 120) * 4;
    CHECK(s.textures.levels[0][right] == 10 && s.textures.levels[0][right + 1] == 220);
    // the cut is the game's picture's, the relief the copy's
    CHECK(s.cover.levels[0][row + size_t(v.rect[0]) + 10] == 0);
    CHECK(s.cover.levels[0][row + size_t(v.rect[0]) + 120] == 255);
    CHECK(!s.surface.levels.empty() && s.surface.levels[0][right] == 77);
  }
  CHECK(seen);
}

TEST(a_face_that_shines_or_reflects_is_marked_and_its_reflection_gets_a_frame) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  std::string error;
  // Texture 0 a 64 x 64 picture whose finish is 90, reflecting a 16 x 8 picture by the light.
  std::vector<ge::brush::MapPicture> pics = ge::brush::read_map_pictures(pack.bytes);
  CHECK(!pics.empty());
  ge::brush::MapPicture& p = pics[0];
  p.rgba_width = p.rgba_height = 64;
  p.rgba.assign(size_t{64} * 64 * 4, 120);
  p.shine.assign(size_t{64} * 64, 90);
  p.reflection_name = "chrome";
  p.reflection_width = 16, p.reflection_height = 8;
  p.reflection.assign(size_t{16} * 8 * 4, 222);
  p.reflection_lit = true;
  p.reflection_runs = true;
  p.reflection_run = {{2, 1}, {0, 0.75f}, {0, 0.25f}, 1.5f, 0};
  ba::TextureSource source;
  source.pictures = &pics;
  ba::Scene scene;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &scene, &error, source), error);
  CHECK(!scene.marks.empty() && scene.marks.size() <= scene.vertices.size());
  bool seen = false;
  for (size_t i = 0; i < scene.marks.size(); ++i) {
    const uint32_t mark = scene.marks[i];
    if ((mark & ~ba::kKindPolished) == 0) continue;  // a hard face's polish alone
    seen = true;
    CHECK((mark & ba::kKindFinish) != 0 && (mark & ba::kKindReflectLit) != 0);
    CHECK((mark & ba::kKindShines) == 0);
    const uint32_t frame = mark >> ba::kKindReflectShift;
    CHECK(frame >= 1 && frame <= scene.frames.size());
    if (frame < 1 || frame > scene.frames.size()) continue;
    const auto& r = scene.frames[frame - 1];
    CHECK(r[2] == 16 && r[3] == 8);
    // It runs along the face: how it moves is in the two rows after its rectangle.
    CHECK((mark & ba::kKindReflectRuns) != 0 && frame + 2 <= scene.frames.size());
    if (frame + 2 > scene.frames.size()) continue;
    CHECK(scene.frames[frame][0] == 2 && scene.frames[frame][3] == 0.75f);
    CHECK(scene.frames[frame + 1][1] == 0.25f && scene.frames[frame + 1][2] == 1.5f);
    // The reflection's texels in the atlas at its frame; the face's alpha is its finish.
    const size_t on = (size_t(r[1]) * scene.textures.width + size_t(r[0])) * 4;
    CHECK(scene.textures.levels[0][on] == 222 && scene.textures.levels[0][on + 3] == 0);
    const ba::DrawVertex& v = scene.vertices[i];
    const size_t at = (size_t(v.rect[1]) * scene.textures.width + size_t(v.rect[0])) * 4;
    CHECK(scene.textures.levels[0][at] == 120 && scene.textures.levels[0][at + 3] == 90);
    break;
  }
  CHECK(seen);
  // Not a 46 map: a stage at its full colour shows at the light's own 1.
  CHECK(scene.full_light == 1);
}

TEST(a_lit_file_colours_the_light_and_one_from_another_build_is_refused) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  const size_t luxels = own.map.light_rgb.size();
  CHECK(luxels > 0 && luxels % 3 == 0);
  // A version 1 QLIT file: every luxel pure red.
  std::vector<uint8_t> lit = {'Q', 'L', 'I', 'T', 1, 0, 0, 0};
  for (size_t i = 0; i < luxels; i += 3) lit.insert(lit.end(), {200, 0, 0});
  std::string refused;
  ba::Scene red;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &red, &error, {}, lit, &refused), error);
  CHECK(refused.empty());
  CHECK(red.map.light_rgb[0] == 200 && red.map.light_rgb[1] == 0 && red.map.light_rgb[2] == 0);
  // The lightmap atlas carries it: some luxel red with no green, where the grey map had none.
  const auto reddish = [](const ba::Scene& s) {
    const ba::Texels& l = s.light.levels[0];
    for (size_t i = 0; i + 3 < l.size(); i += 4)
      if (l[i] > 0 && l[i + 1] == 0 && l[i + 2] == 0) return true;
    return false;
  };
  CHECK(reddish(red) && !reddish(own));
  // One luxel short: another compile's light, refused, and the map keeps its own.
  lit.resize(lit.size() - 3);
  ba::Scene kept;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &kept, &error, {}, lit, &refused),
            error);
  CHECK(!refused.empty());
  CHECK(kept.map.light_rgb == own.map.light_rgb);
}

TEST(a_light_is_seen_by_its_fire_its_globe_or_a_glowing_face_within_reach) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene s;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &s, &error), error);
  CHECK(!s.face_runs.empty() && !s.textures.levels.empty());
  // A wall's point: the first drawn solid face's first vertex.
  const float* wall = nullptr;
  for (const auto& [first, count] : s.face_runs) {
    if (count >= 3 && s.vertices[s.indices[first]].kind == uint32_t(ba::kSolid)) {
      wall = s.vertices[s.indices[first]].pos;
      break;
    }
  }
  CHECK(wall != nullptr);
  if (wall == nullptr) return;
  // A point in the air: the one of a half-metre grid furthest from every drawn face's box.
  const auto off_faces = [&](const double q[3]) {
    double nearest = 1e30;
    for (const auto& [first, count] : s.face_runs) {
      if (count < 3) continue;
      double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
      for (uint32_t i = first; i < first + count; ++i)
        for (int k = 0; k < 3; ++k) {
          lo[k] = std::min(lo[k], double(s.vertices[s.indices[i]].pos[k]));
          hi[k] = std::max(hi[k], double(s.vertices[s.indices[i]].pos[k]));
        }
      double d2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double out = std::max({lo[k] - q[k], q[k] - hi[k], 0.0});
        d2 += out * out;
      }
      nearest = std::min(nearest, d2);
    }
    return std::sqrt(nearest);
  };
  double mid[3] = {0, 0, 0}, best = -1;
  const auto steps = [&](int k) { return int((s.maxs[k] - s.mins[k]) / 0.5); };
  for (int i = 0; i <= steps(0); ++i)
    for (int j = 0; j <= steps(1); ++j)
      for (int m = 0; m <= steps(2); ++m) {
        const double q[3] = {s.mins[0] + 0.5 * i, s.mins[1] + 0.5 * j, s.mins[2] + 0.5 * m};
        if (const double d = off_faces(q); d > best) {
          best = d;
          for (int k = 0; k < 3; ++k) mid[k] = q[k];
        }
      }
  CHECK_MSG(best > 2 * ba::kFixtureM,
            "the fixture's hall should hold a point a few metres off every face");
  const auto light_at = [](const double p[3]) {
    ba::PointLight l;
    for (int k = 0; k < 3; ++k) l.pos[k] = p[k];
    return l;
  };
  const double near[3] = {wall[0] + 0.5 * ba::kFixtureM, double(wall[1]), double(wall[2])};
  s.lights = {light_at(near), light_at(mid), light_at(mid), light_at(mid)};
  s.lights[2].flame = true;
  s.lights[3].globe = true;
  // No texel glows: only the flame and the globe show.
  for (size_t i = 3; i < s.textures.levels[0].size(); i += 4) s.textures.levels[0][i] = 0;
  CHECK(ba::seen_lights(s) == 2);
  CHECK(!s.lights[0].seen && !s.lights[1].seen && s.lights[2].seen && s.lights[3].seen);
  // Every texel glows: the light beside a wall is at its fitting, the one in the air is not.
  for (size_t i = 3; i < s.textures.levels[0].size(); i += 4) s.textures.levels[0][i] = 255;
  CHECK(ba::seen_lights(s) == 3);
  CHECK(s.lights[0].seen && !s.lights[1].seen);
}

TEST(a_38_maps_windows_are_drawn_see_through_and_unlit) {
  // The sample's walls a window its map draws a third opaque (the fixture's `window` name): their
  // own kind, with no lightmap (drawn as painted); the floors and ceilings stay solid.
  ge::brush::Fixture f = ge::brush::sample_fixture();
  for (ge::brush::FixtureRoom& r : f.rooms) r.wall = "window";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/glass.bsp", 0, uint32_t(map.size())});
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/glass.bsp", grey_palette(), &s, &error), error);
  CHECK(s.counts[ba::kSolid] > 0);
  CHECK(s.counts[ba::kGlassThin] > 0);
  CHECK(s.counts[ba::kGlass] == 0);
  for (const ba::DrawVertex& v : s.vertices)
    if (v.kind == ba::kGlassThin) CHECK(v.lm[0] < 0 && v.lm[1] < 0);
}

TEST(a_38_map_s_see_through_liquid_carries_its_own_opacity) {
  // A warped floor its map draws a third opaque keeps its liquid's kind, with no lightmap and its
  // opacity beside it (lm -1 and a third: bsp_draw.hpp's face_alpha); a whole one carries -1 -1.
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.rooms[0].floor = "*window_water";
  f.rooms[1].floor = "*water1";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/pool.bsp", 0, uint32_t(map.size())});
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/pool.bsp", grey_palette(), &s, &error), error);
  int third = 0, whole = 0;
  for (const ba::DrawVertex& v : s.vertices) {
    if (v.kind != ba::kWater && v.kind != ba::kWarp) continue;
    CHECK(v.lm[0] == -1);
    if (v.lm[1] > 0) {
      CHECK(std::abs(v.lm[1] - 1.0f / 3) < 1e-6f);
      ++third;
    } else {
      CHECK(v.lm[1] == -1);
      ++whole;
    }
  }
  CHECK(third > 0 && whole > 0);
}

TEST(a_38_maps_warped_see_through_faces_on_no_liquid_stay_warped_and_see_through) {
  // A face its map marks warped and two thirds opaque on a brush that holds no liquid (the
  // fixture's `veil` name): its own kind, warped and drawn in the see-through pass, never solid.
  ge::brush::Fixture f = ge::brush::sample_fixture();
  for (ge::brush::FixtureRoom& r : f.rooms) r.wall = "veil";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/veil.bsp", 0, uint32_t(map.size())});
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/veil.bsp", grey_palette(), &s, &error), error);
  CHECK(s.counts[ba::kSolid] > 0);
  CHECK(s.counts[ba::kWarpGlass] > 0);
  CHECK(s.counts[ba::kWarp] == 0 && s.counts[ba::kWarpGlassThin] == 0);
  for (const ba::DrawVertex& v : s.vertices)
    if (v.kind == ba::kWarpGlass) CHECK(v.lm[0] < 0 && v.lm[1] < 0);
}

TEST(a_38_map_s_lamps_glow_in_their_bright_texels_and_a_flowing_face_slides) {
  // The hall's ceiling a lamp, the side room's floor flowing; every texture 16 x 16, its left half
  // bright and its right half dim.
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.rooms[0].ceiling = "lamp1";
  f.rooms[2].floor = "flow1";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ge::brush::Map read;
  CHECK_MSG(ge::brush::read_bsp(map, &read, &error), error);
  std::vector<uint8_t> half(size_t{16} * 16);
  for (size_t i = 0; i < half.size(); ++i) half[i] = i % 16 < 8 ? 250 : 60;
  std::vector<ge::brush::MapPicture> pics(read.textures.size());
  for (size_t i = 0; i < pics.size(); ++i) {
    pics[i].name = read.textures[i].name;
    pics[i].width = pics[i].height = 16;
    for (const uint8_t*& l : pics[i].level) l = half.data();
  }
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/lamps.bsp", 0, uint32_t(map.size())});
  // The atlas's alpha at texel (x, y) of the first face of the texture named `name`, and whether
  // that texture's faces flow.
  struct Seen {
    int bright = -1, dim = -1;
    bool flows = false;
  };
  const auto look = [&](const ba::Scene& s, const std::string& name) {
    Seen out;
    for (size_t si = 0; si < s.map.surfaces.size(); ++si) {
      const uint32_t first = s.face_runs[si][0], count = s.face_runs[si][1];
      if (count < 3 || s.map.textures[s.map.surfaces[si].texture].name != name) continue;
      const ba::DrawVertex& v = s.vertices[s.indices[first]];
      const size_t row = size_t(v.rect[1] + 4) * s.textures.width;
      out.bright = s.textures.levels[0][(row + size_t(v.rect[0]) + 2) * 4 + 3];
      out.dim = s.textures.levels[0][(row + size_t(v.rect[0]) + 12) * 4 + 3];
      out.flows = (v.anim & ba::kAnimFlowing) != 0;
      break;
    }
    return out;
  };
  ba::TextureSource source;
  source.pictures = &pics;
  ba::Scene plain, lit;
  CHECK_MSG(ba::load_scene(pack, "maps/lamps.bsp", grey_palette(), &plain, &error, source), error);
  source.lamps = true;
  CHECK_MSG(ba::load_scene(pack, "maps/lamps.bsp", grey_palette(), &lit, &error, source), error);
  // Asked for, the lamp's bright half glows and its dim half does not; never a wall's.
  const Seen lamp = look(lit, "fixture/lamp1"), wall = look(lit, "fixture/metal");
  CHECK(lamp.bright == 255 && lamp.dim == 0);
  CHECK(wall.bright == 0 && wall.dim == 0);
  // Not asked for: no texel of a 38 map glows.
  CHECK(look(plain, "fixture/lamp1").bright == 0);
  // The flowing texture's faces carry the bit; no other's.
  CHECK(look(plain, "fixture/flow1").flows);
  CHECK(!lamp.flows && !wall.flows);
  // A picture the game made of its material says itself what glows: none here (q3dm12's pale trim
  // round its lamps glowed white).
  std::vector<uint8_t> made(size_t{16} * 16 * 4, 255);
  for (ge::brush::MapPicture& p : pics) {
    p.rgba = made;
    p.rgba_width = p.rgba_height = 16;
  }
  ba::Scene played;
  CHECK_MSG(ba::load_scene(pack, "maps/lamps.bsp", grey_palette(), &played, &error, source), error);
  CHECK(look(played, "fixture/lamp1").bright == 0);
}

TEST(a_glided_light_style_meets_each_letter_and_eases_between) {
  // "az": a at 0, z at 0.1 s; half way the glide is half way, the stepped style still at a.
  CHECK(ba::style_level_glided("az", 0.0) == ba::style_level("az", 0.0));
  CHECK(std::fabs(ba::style_level_glided("az", 0.1) - ba::style_level("az", 0.1)) < 1e-9);
  const double mid = ba::style_level_glided("az", 0.05);
  const double z = ba::style_level("az", 0.1);
  CHECK(std::fabs(mid - 0.5 * z) < 1e-9);
  CHECK(ba::style_level("az", 0.05) == 0.0);
  CHECK(ba::style_level_glided("", 3.7) == 1.0);
  CHECK(ba::style_level_glided("m", 3.7) == 1.0);
}

TEST(a_lerped_light_style_moves_in_a_straight_line_between_letters) {
  // "az": a quarter of the way from a to z a quarter of the tenth in, where the glide's ease is
  // still under it; each letter met on its tenth.
  const double z = ba::style_level("az", 0.1);
  CHECK(std::fabs(ba::style_level_lerped("az", 0.025) - 0.25 * z) < 1e-9);
  CHECK(ba::style_level_glided("az", 0.025) < ba::style_level_lerped("az", 0.025));
  CHECK(std::fabs(ba::style_level_lerped("az", 0.1) - z) < 1e-9);
  CHECK(ba::style_level_lerped("", 1.3) == 1.0);
}

// The sky and the liquids are left to the pack by what the map says they are, not by their names:
// a 38 map's warped floor and sky ceiling (named under their folder, so no name starts with `*` or
// "sky") are never asked for, every other texture is.
TEST(a_38_map_s_liquid_and_sky_are_never_replaced) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.rooms[1].floor = "*water1";
  f.rooms[1].ceiling = "sky1";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ge::brush::Map read;
  CHECK_MSG(ge::brush::read_bsp(map, &read, &error), error);
  std::vector<uint8_t> flat(size_t{16} * 16, 100);
  std::vector<ge::brush::MapPicture> pics(read.textures.size());
  for (size_t i = 0; i < pics.size(); ++i) {
    pics[i].name = read.textures[i].name;
    pics[i].width = pics[i].height = 16;
    for (const uint8_t*& l : pics[i].level) l = flat.data();
  }
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/kinds.bsp", 0, uint32_t(map.size())});
  struct Asked {  // from several threads at once
    std::mutex lock;
    std::vector<std::string> names;
  } asked;
  ba::TextureSource source;
  source.pictures = &pics;
  source.user = &asked;
  source.replace = [](void* user, std::string_view name, uint32_t, uint32_t,
                      std::span<const uint8_t>, std::span<const uint8_t>, std::vector<uint8_t>*) {
    Asked& a = *static_cast<Asked*>(user);
    const std::lock_guard<std::mutex> held(a.lock);
    a.names.emplace_back(name);
    return false;
  };
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/kinds.bsp", grey_palette(), &s, &error, source), error);
  bool water = false, sky = false, metal = false;
  for (const std::string& n : asked.names) {
    water = water || n.find("water1") != std::string::npos;
    sky = sky || n.find("sky1") != std::string::npos;
    metal = metal || n == "fixture/metal";
  }
  CHECK(!water && !sky && metal);
  bool read_water = false, read_sky = false;  // the map does mark them
  for (const ge::brush::Texture& t : read.textures) {
    read_water = read_water || (t.name.find("water1") != std::string::npos &&
                                t.liquid != ge::brush::Liquid::none);
    read_sky = read_sky || (t.name.find("sky1") != std::string::npos && t.sky);
  }
  CHECK(read_water && read_sky);
}

TEST(a_plain_face_the_light_never_reached_is_dark_on_a_quake_map_only) {
  // The sample's first face stripped of its lightmap (offset -1, no styles), as the light step
  // leaves a face no light reaches: on a version 29 map it is drawn unlit (lightmap -2), as the
  // original game draws it black; on a 38 map a face with no lightmap stays lit full (-1).
  for (const ge::brush::Family fam : {ge::brush::Family::v29, ge::brush::Family::v38}) {
    std::vector<uint8_t> map;
    std::string error;
    CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), fam, &map, &error), error);
    const int faces_lump = fam == ge::brush::Family::v29 ? 7 : 6;
    const size_t dir = fam == ge::brush::Family::v29 ? 4 : 8;  // 38 has its magic first
    uint32_t at = 0;
    std::memcpy(&at, map.data() + dir + 8 * size_t(faces_lump), 4);
    for (int k = 0; k < 4; ++k) map[at + 12 + size_t(k)] = 255;
    const int32_t none = -1;
    std::memcpy(map.data() + at + 16, &none, 4);
    ba::Pack pack;
    pack.bytes = map;
    pack.files.push_back({"maps/dark.bsp", 0, uint32_t(map.size())});
    ba::Scene s;
    CHECK_MSG(ba::load_scene(pack, "maps/dark.bsp", grey_palette(), &s, &error), error);
    size_t dark = 0, full = 0;
    for (const ba::DrawVertex& v : s.vertices) {
      if (v.kind != ba::kSolid) continue;
      dark += v.lm[0] < -1.5f ? 1 : 0;
      full += v.lm[0] < 0 && v.lm[0] > -1.5f ? 1 : 0;
    }
    if (fam == ge::brush::Family::v29) {
      CHECK(dark > 0 && full == 0);
    } else {
      CHECK(dark == 0 && full > 0);
    }
  }
}

// A texture with an alternate cycle (a button's "+0" lit look and "+a" spent look) is animated
// even with one main frame: its block in `frames` is a head naming the alternate's frames, the
// main frames, then the alternate's; the alternate's own faces are drawn still.
TEST(a_texture_with_an_alternate_cycle_carries_a_head_naming_it) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.rooms[0].floor = "+0button";
  f.rooms[0].ceiling = "+abutton";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v29, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/button.bsp", 0, uint32_t(map.size())});
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/button.bsp", grey_palette(), &s, &error), error);
  const auto first_vertex = [&](const std::string& name) -> const ba::DrawVertex* {
    for (size_t si = 0; si < s.map.surfaces.size(); ++si) {
      const uint32_t first = s.face_runs[si][0], count = s.face_runs[si][1];
      if (count >= 3 && s.map.textures[s.map.surfaces[si].texture].name == name)
        return &s.vertices[s.indices[first]];
    }
    return nullptr;
  };
  const ba::DrawVertex* lit = first_vertex("+0button");
  const ba::DrawVertex* spent = first_vertex("+abutton");
  CHECK(lit != nullptr && spent != nullptr);
  if (lit == nullptr || spent == nullptr) return;
  const uint32_t first = lit->anim & 0xffffu, count = (lit->anim >> 16) & 127u;
  CHECK(count == 1 && first >= 1 && first + 2 <= s.frames.size());
  if (count != 1 || first < 1 || first + 2 > s.frames.size()) return;
  const auto& head = s.frames[first - 1];
  CHECK(head[0] == float(first + 1) && head[1] == 1.0f);  // the alternate's one frame, next
  for (int k = 0; k < 4; ++k) {
    CHECK(s.frames[first][size_t(k)] == lit->rect[k]);        // the main frame: the lit look
    CHECK(s.frames[first + 1][size_t(k)] == spent->rect[k]);  // the alternate: the spent look
  }
  CHECK(spent->anim == 0);
}

TEST(the_palette_indices_sit_beside_the_colours_until_a_texture_is_replaced) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  const ba::Atlas& ix = own.palette_indices;
  CHECK(ix.width == own.textures.width && ix.height == own.textures.height);
  CHECK(ix.mips == own.textures.mips && ix.levels.size() == own.textures.levels.size());
  // The map's own four mips: every texel's colour is its index's colour in the palette.
  size_t lit = 0;
  for (uint32_t k = 0; k < 4 && k < ix.levels.size(); ++k) {
    const size_t n = size_t(ix.width >> k) * (ix.height >> k);
    CHECK(ix.levels[k].size() == n);
    for (size_t t = 0; t < n; ++t) {
      const uint8_t idx = ix.levels[k][t];
      for (size_t c = 0; c < 3; ++c)
        CHECK(own.textures.levels[k][t * 4 + c] == palette[size_t(idx) * 3 + c]);
      lit += idx != 0;
    }
  }
  CHECK(lit > 0);

  // A texture replaced: there are no indices to draw by, so none are kept.
  struct Once {
    static bool replace(void*, std::string_view, uint32_t w, uint32_t h, std::span<const uint8_t>,
                        std::span<const uint8_t>, std::vector<uint8_t>* rgba) {
      rgba->assign(size_t(w) * h * 4, 90);
      return true;
    }
  };
  ba::Scene replaced;
  CHECK_MSG(
      ba::load_scene(pack, "maps/hall.bsp", palette, &replaced, &error, {&Once::replace, nullptr}),
      error);
  CHECK(replaced.palette_indices.levels.empty());
}

TEST(the_colormap_resolves_each_row_through_the_palette_and_refuses_a_short_one) {
  ba::Scene s;
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < 256; i++) {
    palette[i * 3] = uint8_t(i);
    palette[i * 3 + 1] = uint8_t(255 - i);
    palette[i * 3 + 2] = uint8_t(i / 2);
  }
  std::vector<uint8_t> rows(size_t(ba::kColormapRows) * 256);
  for (size_t r = 0; r < ba::kColormapRows; r++)
    for (size_t i = 0; i < 256; i++) rows[r * 256 + i] = uint8_t((i + r) & 255);
  CHECK(ba::set_colormap(s, rows, palette));
  CHECK(s.colormap.width == 256 && s.colormap.height == ba::kColormapRows + 1);
  CHECK(s.colormap.levels.size() == 1);
  const auto& px = s.colormap.levels[0];
  for (size_t r : {size_t(0), size_t(31), size_t(63)})
    for (size_t i : {size_t(0), size_t(7), size_t(255)}) {
      const size_t at = (r * 256 + i) * 4;
      const size_t idx = (i + r) & 255;
      CHECK(px[at] == palette[idx * 3] && px[at + 1] == palette[idx * 3 + 1]);
      CHECK(px[at + 2] == palette[idx * 3 + 2] && px[at + 3] == 255);
    }
  for (size_t i : {size_t(0), size_t(7), size_t(255)}) {  // the palette's own row
    const size_t at = (size_t(ba::kPaletteRow) * 256 + i) * 4;
    CHECK(px[at] == palette[i * 3] && px[at + 1] == palette[i * 3 + 1]);
    CHECK(px[at + 2] == palette[i * 3 + 2]);
  }
  // With 256 more rows the blend table follows the palette's row, resolved the same way.
  std::vector<uint8_t> tall = rows;
  tall.resize(rows.size() + size_t(ba::kBlendRows) * 256);
  for (size_t i = rows.size(); i < tall.size(); i++) tall[i] = uint8_t((i * 7) & 255);
  CHECK(ba::set_colormap(s, tall, palette));
  CHECK(s.colormap.height > ba::kCellsRow);  // and the palette's cells under it
  CHECK(s.colormap.levels[0].size() == size_t(s.colormap.height) * 1024);
  for (size_t r : {size_t(0), size_t(100), size_t(255)}) {
    const size_t at = ((size_t(ba::kBlendRow) + r) * 256 + 9) * 4;
    const size_t idx = tall[rows.size() + r * 256 + 9];
    CHECK(s.colormap.levels[0][at] == palette[idx * 3]);
    CHECK(s.colormap.levels[0][at + 1] == palette[idx * 3 + 1]);
  }
  CHECK(ba::set_colormap(s, rows, palette));
  rows.resize(rows.size() - 1);
  CHECK(!ba::set_colormap(s, rows, palette));
  CHECK(s.colormap.levels.empty());
}

TEST(the_3d_card_mips_sit_under_the_textures_gamma_first_then_a_mean_of_four) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  ba::Scene own, boxed;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &own, &error), error);
  ba::TextureSource source;
  source.box_gamma = 0.7;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &boxed, &error, source), error);
  CHECK(own.box_row == 0);
  CHECK(boxed.box_row == own.textures.height && boxed.textures.height == 2 * own.textures.height);
  CHECK(boxed.textures.width == own.textures.width && boxed.textures.mips == own.textures.mips);
  const uint32_t w = boxed.textures.width, row = boxed.box_row;
  // The top half is the plain atlas; under it level 0 is each colour through the gamma.
  const auto& top = boxed.textures.levels[0];
  CHECK(std::equal(own.textures.levels[0].begin(), own.textures.levels[0].end(), top.begin()));
  size_t differ = 0;
  const ba::DrawVertex& v = boxed.vertices.front();  // inside one texture's rectangle
  const auto x0 = uint32_t(v.rect[0]), y0 = uint32_t(v.rect[1]) + row;
  for (uint32_t y = 0; y < uint32_t(v.rect[3]); ++y)
    for (uint32_t x = 0; x < uint32_t(v.rect[2]); ++x)
      for (uint32_t ch = 0; ch < 4; ++ch) {
        const uint8_t c = top[(size_t(y0 - row + y) * w + x0 + x) * 4 + ch];
        const uint8_t g = top[(size_t(y0 + y) * w + x0 + x) * 4 + ch];
        if (ch == 3) {
          CHECK(g == c);  // the texel's marks stay
          continue;
        }
        const auto want = uint8_t(
            std::clamp(std::floor(std::pow((c + 1) / 256.0, 0.7) * 255.0 + 0.5), 0.0, 255.0));
        CHECK(g == want);
        differ += g != c ? 1 : 0;
      }
  CHECK(differ > 0);
  // Level 1 under the row: the mean of the four texels above it, rounded down (a texture's own
  // rectangle is a multiple of the mips' step, so a texel's four are its own texture's).
  const auto& l0 = boxed.textures.levels[0];
  const auto& l1 = boxed.textures.levels[1];
  for (uint32_t y = 0; y < 2; ++y)
    for (uint32_t x = 0; x < 2; ++x)
      for (uint32_t c = 0; c < 3; ++c) {
        const size_t px = x0 + 2 * x, py = y0 + 2 * y;
        const int sum = l0[(py * w + px) * 4 + c] + l0[(py * w + px + 1) * 4 + c] +
                        l0[((py + 1) * w + px) * 4 + c] + l0[((py + 1) * w + px + 1) * 4 + c];
        CHECK(l1[((y0 / 2 + y) * (w / 2) + x0 / 2 + x) * 4 + c] == sum / 4);
      }
}

TEST(a_texture_of_an_odd_size_is_stretched_to_powers_of_two_in_the_3d_cards_copy_alone) {
  const ba::Pack pack = fixture_pack();
  const std::vector<uint8_t> palette = grey_palette();
  // Texture 0 taken as 48 x 40 texels of its own: held 64 x 64.
  std::vector<ge::brush::MapPicture> pics = ge::brush::read_map_pictures(pack.bytes);
  CHECK(!pics.empty() && pics[0].width == 64 && pics[0].height == 64);
  pics[0].width = 48, pics[0].height = 40;
  ba::TextureSource source;
  source.pictures = &pics;
  source.box_gamma = 1;
  ba::Scene plain, s;
  std::string error;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &plain, &error, source), error);
  source.box_stretch = true;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &s, &error, source), error);
  CHECK(!plain.box_stretched && s.box_stretched && s.box_row > 0);
  CHECK(plain.textures.mips == 4 && s.textures.mips == 6);
  const auto& l0 = s.textures.levels[0];
  const auto& l1 = s.textures.levels[1];
  const size_t w = s.textures.width;
  bool seen = false;
  for (const ba::DrawVertex& v : s.vertices) {
    if (v.rect[2] != 48) continue;  // the face's own rectangle keeps the painted size
    CHECK(v.rect[3] == 40);
    seen = true;
    const auto x0 = size_t(v.rect[0]), y0 = size_t(v.rect[1]);
    for (size_t y = 0; y < 64; ++y)
      for (size_t x = 0; x < 64; ++x) {
        // 48 across 64: from the texel's middle; 40 down 64: from its top.
        const size_t fx = (2 * x + 1) * 48 / 128, fy = y * 40 / 64;
        const double c = l0[((y0 + fy) * w + x0 + fx) * 4];
        CHECK(l0[((y0 + s.box_row + y) * w + x0 + x) * 4] ==
              uint8_t(std::floor((c + 1) / 256.0 * 255.0 + 0.5)));  // through the gamma, 1 here
      }
    // Its mips come from the stretched texels: the last of level 1 too.
    const size_t px = x0 + 62, py = y0 + s.box_row + 62;
    const int sum = l0[(py * w + px) * 4] + l0[(py * w + px + 1) * 4] +
                    l0[((py + 1) * w + px) * 4] + l0[((py + 1) * w + px + 1) * 4];
    CHECK(l1[(py / 2 * (w / 2) + px / 2) * 4] == sum / 4);
    break;
  }
  CHECK(seen);
}

TEST(a_29_map_s_sky_is_cut_on_the_grid_and_a_38_map_s_is_left) {
  for (const ge::brush::Family family : {ge::brush::Family::v29, ge::brush::Family::v38}) {
    std::vector<uint8_t> map;
    std::string error;
    CHECK_MSG(ge::brush::write_bsp(ge::brush::yard_fixture(), family, &map, &error), error);
    ba::Pack pack;
    pack.bytes = map;
    pack.files.push_back({"maps/yard.bsp", 0, uint32_t(map.size())});
    ba::Scene plain, cut;
    CHECK_MSG(ba::load_scene(pack, "maps/yard.bsp", grey_palette(), &plain, &error), error);
    ba::TextureSource source;
    source.warp_grid = 128;
    CHECK_MSG(ba::load_scene(pack, "maps/yard.bsp", grey_palette(), &cut, &error, source), error);
    size_t skies = 0;
    for (size_t si = 0; si < cut.face_runs.size(); ++si) {
      const bool sky = cut.map.surfaces[si].kind == ge::brush::SurfaceKind::sky;
      const uint32_t was = plain.face_runs[si][1], now = cut.face_runs[si][1];
      skies += sky ? 1 : 0;
      // the yard's sky is 640 units wide at the least: more pieces than its two triangles
      CHECK(sky && family == ge::brush::Family::v29 ? now > was : now == was);
    }
    CHECK(skies > 0);
  }
}

TEST(a_liquid_s_face_is_cut_on_the_ripple_grid_and_every_other_face_is_left) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.rooms[1].floor = "*water1";
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/pool.bsp", 0, uint32_t(map.size())});
  ba::Scene plain, cut;
  CHECK_MSG(ba::load_scene(pack, "maps/pool.bsp", grey_palette(), &plain, &error), error);
  ba::TextureSource source;
  source.warp_grid = 64;
  source.warp_centre = true;
  source.warp_reach = 4;
  CHECK_MSG(ba::load_scene(pack, "maps/pool.bsp", grey_palette(), &cut, &error, source), error);
  CHECK(!plain.warp_grid && cut.warp_grid && cut.warp_reach == 4);
  CHECK(cut.face_runs.size() == plain.face_runs.size());
  size_t liquid = 0, more = 0;
  for (size_t si = 0; si < cut.face_runs.size(); ++si) {
    const bool wet = cut.map.surfaces[si].kind == ge::brush::SurfaceKind::liquid;
    if (!wet) {
      CHECK(cut.face_runs[si][1] == plain.face_runs[si][1]);
      continue;
    }
    ++liquid;
    more += cut.face_runs[si][1] > plain.face_runs[si][1] ? 1 : 0;
    // Each piece is a fan from its middle: the cut face lies in the same plane, the same kind.
    const uint32_t first = cut.face_runs[si][0], count = cut.face_runs[si][1];
    const float level = cut.vertices[cut.indices[first]].pos[1];
    for (uint32_t i = first; i < first + count; ++i) {
      const ba::DrawVertex& v = cut.vertices[cut.indices[i]];
      CHECK(v.kind == plain.vertices[plain.indices[plain.face_runs[si][0]]].kind);
      CHECK(std::abs(v.pos[1] - level) < 1e-4f);
    }
  }
  CHECK(liquid > 0 && more > 0);
}

TEST(a_46_maps_coordinates_light_and_face_marks_become_the_scenes) {
  namespace br = ge::brush;
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v46, &file, &error), error);
  // Every vertex a colour of its own: the vertex lump is entry 10 of the directory (an offset
  // and a length each, after the eight bytes of the file's mark and version), 44 bytes a vertex,
  // its colour the last four.
  uint32_t lump[2];
  std::memcpy(lump, &file[8 + 10 * 8], 8);
  for (uint32_t i = 0; i < lump[1] / 44; ++i) {
    uint8_t* rgba = &file[lump[0] + i * 44 + 40];
    rgba[0] = uint8_t(i * 7 % 120), rgba[1] = uint8_t(i * 13 % 120),
    rgba[2] = uint8_t(i * 29 % 120);
  }
  br::Map map;
  CHECK_MSG(br::read_bsp(file, &map, &error), error);
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(file.size())});

  // The textures the plain lightmapped faces show, in the order met: the first is lit by its
  // vertices, the second hidden, the third a thin window; every picture is 8 x 4.
  std::vector<uint32_t> met;
  for (const br::Surface& sf : map.surfaces) {
    if (sf.kind != br::SurfaceKind::planar || sf.lightmap < 0 || sf.count == 0) continue;
    if (std::find(met.begin(), met.end(), sf.texture) == met.end()) met.push_back(sf.texture);
  }
  CHECK(met.size() >= 4);
  if (met.size() < 4) return;
  std::vector<br::MapPicture> pictures(map.textures.size());
  for (size_t i = 0; i < pictures.size(); ++i) {
    pictures[i].name = map.textures[i].name;
    pictures[i].rgba.assign(size_t{8} * 4 * 4, uint8_t(50 + i));
    pictures[i].rgba_width = 8, pictures[i].rgba_height = 4;
    pictures[i].light = br::FaceLight::map_or_full;
  }
  pictures[met[0]].light = br::FaceLight::vertices;
  pictures[met[1]].hidden = true;
  pictures[met[2]].opacity = 0.3f;
  pictures[met[3]].both_sides = true;  // a grate, seen from behind too
  ba::TextureSource source;
  source.pictures = &pictures;
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", grey_palette(), &s, &error, source), error);
  CHECK(s.light_layers == 1 && !s.light.levels.empty());
  const ba::Texels& atlas = s.light.levels[0];
  const auto luxel = [&](float u, float v) {
    const auto x = uint32_t(u * float(s.light.width)), y = uint32_t(v * float(s.light.height));
    return &atlas[(size_t(y) * s.light.width + x) * 4];
  };
  int paged = 0, blocks = 0, hidden = 0, windows = 0;
  bool side_by_side = false;
  for (size_t si = 0; si < map.surfaces.size(); ++si) {
    const br::Surface& sf = map.surfaces[si];
    const uint32_t first = s.face_runs[si][0], count = s.face_runs[si][1];
    if (sf.kind != br::SurfaceKind::planar || sf.lightmap < 0 || count == 0) continue;
    for (uint32_t i = 0; i < count; ++i) {
      const ba::DrawVertex& v = s.vertices[s.indices[first + i]];
      const br::Vertex& from = map.vertices[v.source];
      // whole textures to texels
      CHECK(std::fabs(v.st[0] - from.st[0] * 8) < 1e-3f);
      CHECK(std::fabs(v.st[1] - from.st[1] * 4) < 1e-3f);
      if (sf.texture == met[1]) {
        CHECK(v.kind == ba::kHidden);
        ++hidden;
      } else if (sf.texture == met[2]) {
        CHECK(v.kind == ba::kGlassThin && v.lm[0] == -1);
        ++windows;
      } else if (sf.texture == met[0]) {
        // Its own corner of its triangle's block: the vertex's colour, lifted.
        CHECK(s.indices[first + i] == s.indices[first] + i);  // no corner shared
        uint8_t want[3];
        ba::lift_light(&map.vertex_rgba[size_t(v.source) * 4], source.light_lift, want);
        const uint8_t* got = luxel(v.lm[0], v.lm[1]);
        CHECK(got[0] == want[0] && got[1] == want[1] && got[2] == want[2]);
        CHECK(v.styles == 0xffffff00u && v.kind == ba::kSolid);
        ++blocks;
      } else {
        // The page's luxel under the vertex, lifted (a vertex on a luxel's edge is not asked).
        CHECK(v.styles == 0xffffff00u && v.lm[0] >= 0 && v.lm[0] <= 1);
        const br::Lightmap& page = map.lightmaps[size_t(sf.lightmap)];
        const float px = from.lm[0] * float(page.width), py = from.lm[1] * float(page.height);
        const float fx = px - std::floor(px), fy = py - std::floor(py);
        if (fx < 0.1f || fx > 0.9f || fy < 0.1f || fy > 0.9f) continue;
        uint8_t want[3];
        ba::lift_light(&map.light_rgb[page.offset + (size_t(py) * page.width + size_t(px)) * 3],
                       source.light_lift, want);
        const uint8_t* got = luxel(v.lm[0], v.lm[1]);
        CHECK(got[0] == want[0] && got[1] == want[1] && got[2] == want[2]);
        ++paged;
      }
    }
    if (sf.texture == met[0] && count >= 3) {
      // A triangle's first two corners sit side by side in the atlas, a luxel apart: the
      // atlas's filter blends them along the edge between.
      const ba::DrawVertex& a = s.vertices[s.indices[first]];
      const ba::DrawVertex& b = s.vertices[s.indices[first + 1]];
      CHECK(std::fabs((b.lm[0] - a.lm[0]) * float(s.light.width) - 1) < 1e-3f);
      CHECK(a.lm[1] == b.lm[1]);
      side_by_side = true;
    }
  }
  CHECK(paged > 0 && blocks > 0 && hidden > 0 && windows > 0 && side_by_side);
  for (uint32_t si = 0; si < map.surfaces.size(); ++si)
    CHECK(ba::seen_both_sides(s, si) == (map.surfaces[si].texture == met[3]));
}

TEST(a_second_picture_is_mixed_by_each_corners_alpha_at_its_own_scale) {
  namespace br = ge::brush;
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v46, &file, &error), error);
  uint32_t lump[2];  // the vertex lump, as above
  std::memcpy(lump, &file[8 + 10 * 8], 8);
  for (uint32_t i = 0; i < lump[1] / 44; ++i) file[lump[0] + i * 44 + 43] = uint8_t(i * 31 % 256);
  br::Map map;
  CHECK_MSG(br::read_bsp(file, &map, &error), error);
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(file.size())});
  std::vector<br::MapPicture> pictures(map.textures.size());
  for (size_t i = 0; i < pictures.size(); ++i) {
    br::MapPicture& p = pictures[i];
    p.name = map.textures[i].name;
    p.rgba.assign(size_t{8} * 4 * 4, 90);
    p.rgba_width = 8, p.rgba_height = 4;
    p.repeats[0] = 0.5f, p.repeats[1] = 0.25f;
    p.reflection_name = "rock";
    p.reflection_width = 16, p.reflection_height = 8;
    p.reflection.assign(size_t{16} * 8 * 4, 140);
    p.reflection_blends = true;
    p.reflection_run.repeats[0] = 2, p.reflection_run.repeats[1] = 3;
  }
  ba::TextureSource source;
  source.pictures = &pictures;
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", grey_palette(), &s, &error, source), error);
  int seen = 0;
  for (size_t i = 0; i < s.marks.size(); ++i) {
    const uint32_t mark = s.marks[i];
    if ((mark & ba::kKindBlends) == 0) continue;
    ++seen;
    const ba::DrawVertex& v = s.vertices[i];
    CHECK(mark >> ba::kKindBlendShift == map.vertex_rgba[size_t(v.source) * 4 + 3]);
    // Half and a quarter of the 8 x 4 picture a step: its texels at the material's own scale.
    CHECK(std::fabs(v.st[0] - map.vertices[v.source].st[0] * 4) < 1e-3f);
    CHECK(std::fabs(v.st[1] - map.vertices[v.source].st[1] * 1) < 1e-3f);
    const uint32_t frame = (mark >> ba::kKindReflectShift) & ba::kKindBlendFrames;
    CHECK(frame >= 1 && frame < s.frames.size());
    if (frame < 1 || frame >= s.frames.size()) continue;
    const auto& r = s.frames[frame - 1];
    CHECK(r[2] == 16 && r[3] == 8);
    const auto& across = s.frames[frame];
    CHECK(across[0] == 2 && across[1] == 3);
    // Its alpha is kept in the atlas: it says how much of it shows.
    const size_t at = (size_t(r[1]) * s.textures.width + size_t(r[0])) * 4;
    CHECK(s.textures.levels[0][at] == 140 && s.textures.levels[0][at + 3] == 140);
  }
  CHECK(seen > 0);
}

TEST(a_46_maps_curves_are_cut_as_finely_as_the_read_asks) {
  // The sample's vault (a curved patch) read at a tight error has more corners than at the
  // default 4 units, and at the loosest fewer: the scene takes the map as it was read.
  namespace br = ge::brush;
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v46, &file, &error), error);
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(file.size())});
  const auto corners = [&](float patch_error) {
    br::ReadOptions read;
    read.patch_error = patch_error;
    ba::Scene s;
    CHECK_MSG(
        ba::load_scene(pack, "maps/hall.bsp", grey_palette(), &s, &error, {}, {}, nullptr, read),
        error);
    size_t n = 0;
    for (const br::Surface& sf : s.map.surfaces)
      if (sf.kind == br::SurfaceKind::patch) n += sf.count;
    return n;
  };
  const size_t fine = corners(0.25f), plain = corners(4), coarse = corners(64);
  CHECK(plain > 0);
  CHECK_MSG(fine > plain && plain >= coarse,
            std::to_string(fine) + " " + std::to_string(plain) + " " + std::to_string(coarse));
}

TEST(a_liquid_s_face_no_pool_covers_is_in_the_modern_look_s_draw) {
  ba::DrawVertex v{};
  v.kind = ba::kLava;
  v.nrm[1] = 0;  // a curtain
  CHECK(ba::in_draw(v, false, ba::kLava));
  CHECK(ba::in_draw(v, false, ba::kLavaFall));
  CHECK(!ba::in_draw(v, false, ba::kWaterFall));
  CHECK(!ba::in_draw(v, false, ba::kSolid));
  for (const float up : {1.0f, -1.0f}) {  // a pool's top, its underside
    v.nrm[1] = up;
    CHECK(ba::in_draw(v, false, ba::kLava));
    CHECK(!ba::in_draw(v, false, ba::kLavaFall));
    CHECK(ba::in_draw(v, true, ba::kLavaFall));  // a rising vat's top
  }
  v.kind = ba::kSolid;  // a wall is no liquid's
  v.nrm[1] = 0;
  for (const ba::Kind k : {ba::kWaterFall, ba::kSlimeFall, ba::kLavaFall})
    CHECK(!ba::in_draw(v, false, k));
}

TEST(a_pad_teleporter_gets_a_column_kept_apart_from_the_faces) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  std::vector<uint8_t> plain_map, pad_map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &plain_map, &error), error);
  ge::brush::Entity pad;
  pad.pairs = {{"classname", "misc_teleporter"}, {"origin", "64 32 24"}, {"target", "t1"}};
  f.entities.push_back(pad);
  CHECK_MSG(ge::brush::write_bsp(f, ge::brush::Family::v38, &pad_map, &error), error);
  const std::vector<uint8_t> palette = grey_palette();
  const auto scene_of = [&](const std::vector<uint8_t>& map, ba::Scene* s) {
    ba::Pack pack;
    pack.bytes = map;
    pack.files.push_back({"maps/hall.bsp", 0, uint32_t(map.size())});
    CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, s, &error), error);
  };
  ba::Scene plain, padded;
  scene_of(plain_map, &plain);
  scene_of(pad_map, &padded);
  CHECK(plain.column_vertices.empty() && plain.column_portals.empty());
  // The faces and their panels are the map's alone either way.
  CHECK(padded.vertices.size() == plain.vertices.size());
  CHECK(padded.indices.size() == plain.indices.size());
  CHECK(padded.portals.size() == plain.portals.size());
  // Eight sides, two triangles each, every one a teleporter's face, round the pad's middle.
  CHECK(padded.column_indices.size() == 48);
  CHECK(padded.column_portals.size() == 1 && padded.column_portals[0].round);
  const float mid[3] = {64, 32, 24 - 16 + 32};
  double at[3];
  ge::brush::to_engine(mid, at);
  for (int k = 0; k < 3; ++k) CHECK(std::abs(padded.column_portals[0].centre[k] - at[k]) < 1e-4);
  for (const uint32_t i : padded.column_indices) {
    CHECK(i < padded.column_vertices.size());
    const ba::DrawVertex& v = padded.column_vertices[i];
    CHECK(v.kind == ba::kTele);
    const double dx = v.pos[0] - at[0], dz = v.pos[2] - at[2];
    CHECK(std::abs(std::sqrt(dx * dx + dz * dz) - 20 * ge::brush::kUnitM) < 1e-4);
  }
}

TEST(a_46_maps_teleporter_field_carries_the_way_down_from_its_top) {
  // The field's corners say how far below its top they lie, so it fades out up there; read
  // without the fields, the same faces are plain ones.
  namespace br = ge::brush;
  br::Fixture f = br::sample_fixture();
  f.rooms[1].wall = "models/mapobjects/teleporter/energy";  // the east door's walls
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v46, &file, &error), error);
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(file.size())});
  // With the lightmaps the writer gave them, then lit by their vertices, as a placed model's faces
  // are (the pad and its column are one): each face's page is -1.
  const auto word = [&](size_t at) {
    uint32_t w = 0;
    std::memcpy(&w, &pack.bytes[at], 4);
    return w;
  };
  const size_t faces = word(8 + 8 * 13), faces_size = word(12 + 8 * 13);
  for (const auto& [fields, by_vertices] : {std::pair{false, false}, {true, false}, {true, true}}) {
    for (size_t at = faces; by_vertices && at + 104 <= faces + faces_size; at += 104)
      std::memset(&pack.bytes[at + 28], 0xff, 4);
    br::ReadOptions read;
    read.portal_fields = fields;
    ba::Scene s;
    CHECK_MSG(
        ba::load_scene(pack, "maps/hall.bsp", grey_palette(), &s, &error, {}, {}, nullptr, read),
        error);
    int tops = 0, feet = 0, marked = 0;
    for (size_t si = 0; si < s.map.surfaces.size(); ++si) {
      if (!br::portal_field_name(s.map.textures[s.map.surfaces[si].texture].name)) continue;
      const uint32_t first = s.face_runs[si][0], count = s.face_runs[si][1];
      float foot = 1e30f, top = -1e30f;
      for (uint32_t i = first; i < first + count; ++i) {
        const float y = s.vertices[s.indices[i]].pos[1];
        foot = std::min(foot, y), top = std::max(top, y);
      }
      for (uint32_t i = first; i < first + count; ++i) {
        const ba::DrawVertex& v = s.vertices[s.indices[i]];
        CHECK((v.kind == ba::kTele) == fields);
        if (v.kind != ba::kTele) continue;
        ++marked;
        CHECK(v.lm[0] == -1 && (v.styles & ba::kTeleGlowMark) != 0);
        if (top - foot < 1e-3f) continue;
        if (v.pos[1] == top) ++tops, CHECK(v.lm[1] == -1);
        if (v.pos[1] == foot) ++feet, CHECK(v.lm[1] == -2);
      }
    }
    CHECK((marked > 0) == fields && (tops > 0) == fields && (feet > 0) == fields);
  }
}

TEST(a_46_maps_texture_is_a_sky_when_its_material_says_so) {
  namespace br = ge::brush;
  br::Fixture f = br::sample_fixture();
  f.rooms[1].wall = "textures/skies/late";  // the map marks no sky on it
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v46, &file, &error), error);
  const auto skies = [&](const br::ReadOptions& read) {
    br::Map map;
    CHECK_MSG(br::read_bsp(file, &map, &error, read), error);
    int faces = 0;
    for (const br::Surface& sf : map.surfaces)
      if (map.textures[sf.texture].name == "textures/skies/late")
        faces += sf.kind == br::SurfaceKind::sky && map.textures[sf.texture].sky ? 1 : 0;
    return faces;
  };
  CHECK(skies({}) == 0);
  br::ReadOptions read;
  read.sky_of = [](std::string_view name) { return name == "textures/skies/late"; };
  CHECK(skies(read) > 0);
}

TEST(a_46_maps_flame_faces_become_a_fire_when_the_read_asks) {
  // A torch's flame picture is hidden and stood as a fire of the modern look at its foot; a wall
  // of fire and a team's coloured flame keep their own picture.
  namespace br = ge::brush;
  CHECK(br::flame_fire_name("textures/sfx/flame2") &&
        br::flame_fire_name("textures/sfx/xflame1side"));
  CHECK(!br::flame_fire_name("textures/sfx/flame1dark") &&
        !br::flame_fire_name("textures/sfx/flameanim_blue") &&
        !br::flame_fire_name("textures/sfx/fog"));
  br::Fixture f = br::sample_fixture();
  f.rooms[1].wall = "textures/sfx/flame2";  // the east door's walls
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v46, &file, &error), error);
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(file.size())});
  const auto scene_of = [&](bool fires, ba::Scene* s) {
    br::ReadOptions read;
    read.flame_fires = fires;
    CHECK_MSG(
        ba::load_scene(pack, "maps/hall.bsp", grey_palette(), s, &error, {}, {}, nullptr, read),
        error);
  };
  ba::Scene plain, burning;
  scene_of(false, &plain);
  scene_of(true, &burning);
  const auto placed = [](const ba::Scene& s) {
    size_t n = 0;
    for (const ba::PointLight& l : s.lights)
      n += l.fire_placed && l.fire != ba::Fire::none;  // large, or a lantern in the narrow door
    return n;
  };
  // The door's two burning walls stand 64 units apart: a fire each.
  CHECK_MSG(placed(plain) == 0 && placed(burning) == 2,
            std::to_string(placed(plain)) + " " + std::to_string(placed(burning)));
  // Each as tall and as wide as its faces ask, not its kind's own size (a torch as thin as a
  // candle stood on a bowl of fire).
  for (const ba::PointLight& l : burning.lights) {
    if (!l.fire_placed) continue;
    CHECK_MSG(l.fire_box[0] > 0 && l.fire_box[1] > 0, "a fire without its faces' size");
    CHECK(ba::fire_height(l) == ba::kFaceFireTall * l.fire_box[1]);
  }
  size_t flame_faces = 0;
  for (const ba::DrawVertex& v : burning.vertices) {
    for (const br::Surface& sf : burning.map.surfaces) {
      if (!burning.map.textures[sf.texture].fire) continue;
      for (uint32_t i = sf.first; i < sf.first + sf.count; ++i)
        if (burning.map.indices[i] == v.source) {
          CHECK(v.kind == ba::kHidden);
          ++flame_faces;
        }
    }
  }
  CHECK(flame_faces > 0);
  for (const br::Texture& t : plain.map.textures) CHECK(!t.fire);
}
