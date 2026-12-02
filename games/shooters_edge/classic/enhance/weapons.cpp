// The classic pack's held weapons into the view-model layer (weapons.hpp): the frames turned
// into the held frame, the skin and its glow, the line down to the floor's lightmap, the flash
// and the map's flames as point lights.
//
// ge:summary The classic held weapons into view models; the floor's light under the player
// ge:keywords viewmodel held-weapon morph palette fullbright probe lightmap muzzle-flash torch
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_weapons_test.cpp
#include "shooters_edge/classic/enhance/weapons.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

#include "morph/read.hpp"
#include "morph/smooth.hpp"
#include "vfs/pak.hpp"

namespace ge::classic {

namespace {

// The file's eye frame (+x forward, +y left, +z up, units) into the held frame (+x right, +y up,
// +z forward, m). A reflection: the two frames differ in handedness.
void to_held(const float* in, float* out, double scale) {
  out[0] = float(-double(in[1]) * scale);
  out[1] = float(double(in[2]) * scale);
  out[2] = float(double(in[0]) * scale);
}

// The lightmap's colour at (u, v) across lightmap `l`, bilinear between luxel centres.
void luxel_rgb(const brush::Map& map, int32_t l, double u, double v, double out[3]) {
  const brush::Lightmap& lm = map.lightmaps[size_t(l)];
  const double x = std::clamp(u * lm.width - 0.5, 0.0, double(lm.width) - 1);
  const double y = std::clamp(v * lm.height - 0.5, 0.0, double(lm.height) - 1);
  const auto x0 = uint32_t(x), y0 = uint32_t(y);
  const uint32_t x1 = std::min(x0 + 1, lm.width - 1), y1 = std::min(y0 + 1, lm.height - 1);
  const double fx = x - x0, fy = y - y0;
  for (size_t c = 0; c < 3; c++) {
    const auto g = [&](uint32_t a, uint32_t b) {
      return double(map.light_rgb[lm.offset + (size_t(b) * lm.width + a) * 3 + c]);
    };
    out[c] = (g(x0, y0) * (1 - fx) + g(x1, y0) * fx) * (1 - fy) +
             (g(x0, y1) * (1 - fx) + g(x1, y1) * fx) * fy;
  }
}

bool parse_origin(const std::string& s, float out[3]) {
  return std::sscanf(s.c_str(), "%f %f %f", &out[0], &out[1], &out[2]) == 3;
}

// The file's own muzzle flash: glowing triangles parked BEHIND the eye (out of sight) on some
// frames and in front of it on others, as the classic files hide a flash between shots. A lamp
// or a sight glows on every frame in front of the eye and is not marked.
void mark_flame(viewmodel::HeldModel& h) {
  h.flame.assign(h.indices.size() / 3, 0);
  if (h.skin.glow.empty() || h.frames.size() < 2) return;
  const assets::Image& img = h.skin.image;
  for (size_t t = 0; t + 2 < h.indices.size(); t += 3) {
    double u = 0, v = 0;
    for (size_t k = 0; k < 3; k++) {
      u += h.uv[size_t{h.indices[t + k]} * 2] / 3.0;
      v += h.uv[size_t{h.indices[t + k]} * 2 + 1] / 3.0;
    }
    const int x = std::clamp(int(u * img.width), 0, img.width - 1);
    const int y = std::clamp(int(v * img.height), 0, img.height - 1);
    if (h.skin.glow[size_t(y) * size_t(img.width) + size_t(x)] == 0) continue;
    bool behind = false, ahead = false;
    for (const viewmodel::HeldFrame& f : h.frames) {
      double z = 0;
      for (size_t k = 0; k < 3; k++) z += f.positions[size_t{h.indices[t + k]} * 3 + 2];
      (z < 0 ? behind : ahead) = true;
    }
    if (behind && ahead) h.flame[t / 3] = 1;
  }
}

// THE BARRELS, read off the file's own flash: on each firing frame the flash's visible triangles
// stand in front of the barrel that fires, so their base (the mean across, the nearest along) is
// that barrel's mouth on that frame, and the model's own vertices nearest it are the barrel's tip,
// which then ride every frame. A barrel met on several frames is one: two mouths within
// kSameBarrel of each other across the barrels' axis are the same barrel.
void find_barrels(viewmodel::HeldModel& h) {
  constexpr size_t kTipVertices = 8;
  constexpr double kSameBarrel = 0.03;  // m, under a barrel's own width
  h.barrels.clear();
  h.frame_barrel.assign(h.frames.size(), -1);
  if (h.flame.empty()) return;
  const size_t n = h.vertex_count();
  std::vector<uint8_t> in_flame(n, 0);
  for (size_t t = 0; t < h.flame.size(); ++t) {
    if (h.flame[t] == 0) continue;
    for (size_t k = 0; k < 3; ++k) in_flame[h.indices[t * 3 + k]] = 1;
  }
  std::vector<std::array<double, 2>> mouths;
  for (size_t f = 0; f < h.frames.size(); ++f) {
    const std::vector<float>& p = h.frames[f].positions;
    double mouth[3] = {0, 0, 1e18};
    size_t seen = 0;
    for (size_t t = 0; t < h.flame.size(); ++t) {
      if (h.flame[t] == 0) continue;
      double z = 0;
      for (size_t k = 0; k < 3; ++k) z += p[size_t{h.indices[t * 3 + k]} * 3 + 2];
      if (z < 0) continue;  // parked behind the eye: not shown on this frame
      for (size_t k = 0; k < 3; ++k) {
        const size_t v = h.indices[t * 3 + k];
        mouth[0] += p[v * 3];
        mouth[1] += p[v * 3 + 1];
        mouth[2] = std::min(mouth[2], double(p[v * 3 + 2]));
        seen++;
      }
    }
    if (seen == 0) continue;
    mouth[0] /= double(seen);
    mouth[1] /= double(seen);
    std::vector<std::pair<double, uint32_t>> near;
    near.reserve(n);
    for (size_t v = 0; v < n; ++v) {
      if (in_flame[v]) continue;
      const double dx = p[v * 3] - mouth[0], dy = p[v * 3 + 1] - mouth[1],
                   dz = p[v * 3 + 2] - mouth[2];
      near.emplace_back(dx * dx + dy * dy + dz * dz, uint32_t(v));
    }
    std::sort(near.begin(), near.end());  // ties by index: the same pick every time
    int same = -1;
    for (size_t b = 0; b < mouths.size() && same < 0; ++b) {
      const double dx = mouth[0] - mouths[b][0], dy = mouth[1] - mouths[b][1];
      if (dx * dx + dy * dy < kSameBarrel * kSameBarrel) same = int(b);
    }
    if (same < 0) {
      std::vector<uint32_t> tip;
      for (size_t i = 0; i < near.size() && i < kTipVertices; ++i) tip.push_back(near[i].second);
      if (tip.empty()) continue;
      same = int(h.barrels.size());
      h.barrels.push_back(std::move(tip));
      mouths.push_back({mouth[0], mouth[1]});
    }
    h.frame_barrel[f] = int16_t(same);
  }
  if (h.barrels.empty()) h.frame_barrel.clear();
}

}  // namespace

viewmodel::HeldModel held_from_morph(const morph::Model& model, const Palette& palette, int skin) {
  viewmodel::HeldModel out;
  const uint32_t n = model.vertex_count();
  out.frames.reserve(model.frames.size());
  for (const morph::Frame& f : model.frames) {
    viewmodel::HeldFrame h;
    h.name = f.name;
    h.positions.resize(size_t(n) * 3);
    h.normals.resize(size_t(n) * 3);
    const std::vector<float> nrm = morph::frame_normals(model, f);
    for (size_t v = 0; v < n; v++) {
      to_held(&f.positions[v * 3], &h.positions[v * 3], brush::kUnitM);
      to_held(&nrm[v * 3], &h.normals[v * 3], 1.0);
    }
    out.frames.push_back(std::move(h));
  }
  // The reflection turns every front inward; the other winding turns it back out.
  out.indices.reserve(model.indices.size());
  for (size_t t = 0; t + 2 < model.indices.size(); t += 3) {
    out.indices.insert(out.indices.end(),
                       {model.indices[t], model.indices[t + 2], model.indices[t + 1]});
  }
  out.uv = model.st;
  if (!model.skins.empty()) {
    const morph::Skin& s = model.skins[size_t(std::clamp(skin, 0, int(model.skins.size()) - 1))];
    out.skin.image = to_rgba(s.indices, s.width, s.height, palette);
    const std::vector<uint8_t>& rgba = out.skin.image.rgba;
    out.skin.shine.resize(rgba.size() / 4);
    for (size_t i = 0; i < out.skin.shine.size(); i++)
      out.skin.shine[i] = skin_shine(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
    out.skin.glow.resize(s.indices.size());
    bool any = false;
    for (size_t i = 0; i < s.indices.size(); i++) {
      out.skin.glow[i] = s.indices[i] >= kFullbrightFirst ? 1 : 0;
      any = any || out.skin.glow[i] != 0;
    }
    if (!any) out.skin.glow.clear();
  } else {
    out.colour.assign(size_t(n) * 3, 0.5f);
  }
  mark_flame(out);
  viewmodel::find_muzzle(out);
  find_barrels(out);
  return out;
}

uint8_t skin_shine(uint8_t r, uint8_t g, uint8_t b) {
  // Warm: blue the least and red at least most of green (red, orange, brown, yellow), never a
  // violet or a steel blue.
  const int most = std::max({r, g, b}), least = std::min({r, g, b});
  if (most == 0 || b != least || r * 5 < g * 4) return 255;
  const double sat = double(most - least) / double(most);
  // Matte from a saturation of 0.18 (a warm grey still reads as metal) to 0.38 (a stock's brown).
  const double t = std::clamp((sat - 0.18) / 0.20, 0.0, 1.0);
  const double matte = t * t * (3 - 2 * t);
  return static_cast<uint8_t>(std::lround(255.0 * (1 - matte)));
}

viewmodel::PlaceRow classic_weapon_row() {
  viewmodel::PlaceRow row = viewmodel::classic_row();
  row.offset_m[0] = row.offset_m[1] = row.offset_m[2] = 0;
  return row;
}

viewmodel::Probe probe_under(const brush::Map& map, const float at[3], bool* found,
                             float* floor_z) {
  viewmodel::Probe probe;
  probe.ambient[0] = probe.ambient[1] = probe.ambient[2] = 0;
  probe.toward[0] = 0;
  probe.toward[1] = 1;
  probe.toward[2] = 0;
  if (found) *found = false;
  if (map.models.empty()) return probe;
  const brush::Model& world = map.models[0];
  double best = at[2] - kProbeDepth;
  bool hit = false;
  double rgb[3] = {0, 0, 0};
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; s++) {
    if (s >= map.surfaces.size()) break;
    const brush::Surface& surf = map.surfaces[s];
    if (surf.lightmap < 0 || surf.kind != brush::SurfaceKind::planar) continue;
    for (uint32_t t = surf.first; t + 2 < surf.first + surf.count; t += 3) {
      const brush::Vertex& a = map.vertices[map.indices[t]];
      const brush::Vertex& b = map.vertices[map.indices[t + 1]];
      const brush::Vertex& c = map.vertices[map.indices[t + 2]];
      // The line straight down meets the triangle where (x, y) is inside it seen from above.
      const double d = (double(b.pos[1]) - c.pos[1]) * (double(a.pos[0]) - c.pos[0]) +
                       (double(c.pos[0]) - b.pos[0]) * (double(a.pos[1]) - c.pos[1]);
      if (std::abs(d) < 1e-9) continue;  // a wall: seen edge-on from above
      const double w0 = ((double(b.pos[1]) - c.pos[1]) * (double(at[0]) - c.pos[0]) +
                         (double(c.pos[0]) - b.pos[0]) * (double(at[1]) - c.pos[1])) /
                        d;
      const double w1 = ((double(c.pos[1]) - a.pos[1]) * (double(at[0]) - c.pos[0]) +
                         (double(a.pos[0]) - c.pos[0]) * (double(at[1]) - c.pos[1])) /
                        d;
      const double w2 = 1 - w0 - w1;
      if (w0 < 0 || w1 < 0 || w2 < 0) continue;
      const double z = w0 * a.pos[2] + w1 * b.pos[2] + w2 * c.pos[2];
      if (z > at[2] + 1e-3 || z <= best) continue;
      best = z;
      hit = true;
      luxel_rgb(map, surf.lightmap, w0 * a.lm[0] + w1 * b.lm[0] + w2 * c.lm[0],
                w0 * a.lm[1] + w1 * b.lm[1] + w2 * c.lm[1], rgb);
    }
  }
  if (!hit) return probe;
  if (found) *found = true;
  if (floor_z) *floor_z = float(best);
  // A luxel of 128 is the surface as painted: 1 in the light unit. Most of it from every way,
  // the rest from above, so the top of the gun reads a little brighter than its belly.
  for (size_t c = 0; c < 3; c++) {
    const auto l = float(rgb[c] / 128.0);
    probe.ambient[c] = 0.7f * l;
    probe.direct[c] = 0.45f * l;
  }
  return probe;
}

viewmodel::PointLight muzzle_flash_light(const double muzzle[3]) {
  viewmodel::PointLight l;
  for (size_t k = 0; k < 3; k++) l.position[k] = muzzle[k];
  l.colour[0] = 1.0f;
  l.colour[1] = 0.8f;
  l.colour[2] = 0.55f;
  l.intensity = 0.6f;
  l.radius_m = 0.3f;
  l.range_m = float(200 * brush::kUnitM);  // the classic flash reaches 200 units
  return l;
}

std::vector<viewmodel::PointLight> flame_lights(const brush::Map& map) {
  std::vector<viewmodel::PointLight> out;
  for (const brush::Entity& e : map.entities) {
    const std::string& cls = e.get("classname");
    if (cls.rfind("light_torch", 0) != 0 && cls.rfind("light_flame", 0) != 0) continue;
    float o[3];
    if (!parse_origin(e.get("origin"), o)) continue;
    double level = 200;  // the classic default for a light with no `light` key
    if (const std::string& s = e.get("light"); !s.empty()) {
      double v = 0;
      if (std::sscanf(s.c_str(), "%lf", &v) == 1 && v > 0) level = v;
    }
    viewmodel::PointLight l;
    brush::to_engine(o, l.position);
    l.colour[0] = 1.0f;
    l.colour[1] = 0.62f;
    l.colour[2] = 0.3f;
    // The baked light falls off over `level` units; a metre off it is about (level - 40) / 128.
    l.intensity = float(level / 150.0);
    l.range_m = float(level * brush::kUnitM);
    l.radius_m = 0.3f;
    out.push_back(l);
  }
  return out;
}

std::span<const ClassicFire> classic_fires() {
  // As a real gun's flash looks: a few milliseconds of glowing gas, small and dim, the smoke what
  // is left; each preset's shape (the shotguns' short wide flash, the grenade launcher's thump,
  // the rocket launcher's jet) at that scale. A nailgun throws nails, not burning powder: no
  // flame, no flash, and next to no smoke, a breath of haze from the barrel that fired, thin and
  // gone in under half a second, so a stream of them never builds a cloud. The rest leave a short
  // grey puff at the muzzle, a hand or two across and gone in about a second, never a white cloud
  // hanging between the shooter and what he shot (the pack's weapons are drawn at their true size,
  // so the presets' smoke is turned down to it). The rates are Quake's.
  static constexpr std::string_view kPuff =
      "length=0.02,width=0.02,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0.02,"
      "smoke.smoke_grow=0.3,smoke.smoke_time=0.35,smoke.smoke_albedo=0.45,smoke_speed=1.2";
  static constexpr std::string_view kShotgun =
      "life=0.018,length=0.24,width=0.144,glow=0.0175,flash=0.2,sparks=2,light_range=3.6,"
      "smoke.smoke=0.28,smoke.radius=0.1,smoke.smoke_grow=0.9,smoke.smoke_time=0.9,"
      "smoke.smoke_albedo=0.38";
  static constexpr std::string_view kGrenade =
      "life=0.021,length=0.12,width=0.102,glow=0.0175,flash=0.12,sparks=0,light_range=2.4,"
      "smoke.smoke=0.3,smoke.radius=0.1,smoke.smoke_grow=0.8,smoke.smoke_time=1.0,"
      "smoke.smoke_albedo=0.32";
  static constexpr std::string_view kRocket =
      "life=0.036,length=0.54,width=0.12,glow=0.0315,flash=0.22,sparks=3,light_range=5.6,"
      "smoke.smoke=0.3,smoke.radius=0.12,smoke.smoke_grow=0.8,smoke.smoke_time=1.1,"
      "smoke.smoke_albedo=0.35";
  // Quake II's rapid fire guns: a bullet's flash, smaller and shorter than a shotgun's.
  static constexpr std::string_view kBullet =
      "life=0.012,length=0.14,width=0.09,glow=0.012,flash=0.12,sparks=1,light_range=2.8,"
      "smoke.smoke=0.08,smoke.radius=0.06,smoke.smoke_grow=0.5,smoke.smoke_time=0.4,"
      "smoke.smoke_albedo=0.4";
  static constexpr ClassicFire kFires[] = {
      {"v_axe", "", "", 0.5, 2},
      {"v_shot", "muzzle.shotgun", kShotgun, 0.5},
      {"v_shot2", "muzzle.shotgun", kShotgun, 0.7},
      {"v_nail", "muzzle.nailgun", kPuff, 0.1},
      {"v_nail2", "muzzle.nailgun", kPuff, 0.1},
      {"v_rock", "muzzle.grenade", kGrenade, 0.6},
      {"v_rock2", "muzzle.rocket", kRocket, 0.8},
      {"v_light", "", "", 0.1, 1, true},
      // Quake II's, by their models' folders: the energy weapons (blaster, hyperblaster,
      // railgun, BFG) throw no burning powder, so no flame; their light is the hand's flash.
      {"v_blast", "", "", 0.5},
      {"v_shotg", "muzzle.shotgun", kShotgun, 1.0},
      {"v_shotg2", "muzzle.shotgun", kShotgun, 1.0},
      {"v_machn", "muzzle.shotgun", kBullet, 0.1},
      {"v_chain", "muzzle.shotgun", kBullet, 0.1},
      {"v_launch", "muzzle.grenade", kGrenade, 1.0},
      {"v_rocket", "muzzle.rocket", kRocket, 0.8},
      {"v_hyperb", "", "", 0.1},
      {"v_rail", "", "", 1.5},
      {"v_bfg", "", "", 1.0},
      {"v_handgr", "", "", 1.0},
  };
  return kFires;
}

bool find_arc(viewmodel::HeldModel& h) {
  constexpr size_t kTip = 4;  // the prong's vertices nearest the arc's end
  if (h.flame.empty()) return false;
  const size_t n = h.vertex_count();
  std::vector<uint8_t> in_flame(n, 0);
  for (size_t t = 0; t < h.flame.size(); ++t)
    if (h.flame[t] != 0)
      for (size_t k = 0; k < 3; ++k) in_flame[h.indices[t * 3 + k]] = 1;
  // The frame where the flash, in front of the eye, stands widest across the gun (held x).
  int best = -1;
  double span = 0, lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  for (size_t f = 0; f < h.frames.size(); ++f) {
    const std::vector<float>& p = h.frames[f].positions;
    double l[3] = {1e18, 0, 0}, r[3] = {-1e18, 0, 0};
    bool ahead = true, any = false;
    for (size_t v = 0; v < n; ++v) {
      if (in_flame[v] == 0) continue;
      any = true;
      ahead = ahead && p[v * 3 + 2] > 0;
      if (p[v * 3] < l[0])
        for (int k = 0; k < 3; ++k) l[k] = p[v * 3 + size_t(k)];
      if (p[v * 3] > r[0])
        for (int k = 0; k < 3; ++k) r[k] = p[v * 3 + size_t(k)];
    }
    if (!any || !ahead || r[0] - l[0] <= span) continue;
    best = static_cast<int>(f);
    span = r[0] - l[0];
    for (int k = 0; k < 3; ++k) lo[k] = l[k], hi[k] = r[k];
  }
  if (best < 0 || span < kArcSpanM) return false;
  // Each end: the gun's own vertices (not the flash's) nearest it on that frame.
  const std::vector<float>& p = h.frames[size_t(best)].positions;
  for (int e = 0; e < 2; ++e) {
    const double* at = e == 0 ? lo : hi;
    std::vector<std::pair<double, uint32_t>> near;
    for (size_t v = 0; v < n; ++v) {
      if (in_flame[v] != 0) continue;
      double d = 0;
      for (size_t k = 0; k < 3; ++k) d += (p[v * 3 + k] - at[k]) * (p[v * 3 + k] - at[k]);
      near.emplace_back(d, static_cast<uint32_t>(v));
    }
    if (near.size() < kTip) return false;
    std::partial_sort(near.begin(), near.begin() + kTip, near.end());
    h.arc_ends[e].clear();
    for (size_t i = 0; i < kTip; ++i) h.arc_ends[e].push_back(near[i].second);
  }
  return true;
}

const ClassicFire* classic_fire_of(std::string_view path) {
  std::string_view name =
      path.substr(path.rfind('/') == std::string_view::npos ? 0 : path.rfind('/') + 1);
  if (name.size() > 4 && name.substr(name.size() - 4) == ".mdl") name.remove_suffix(4);
  // A model named for its folder (`models/weapons/v_rail/tris.md2`): the folder's name.
  if (name == "tris.md2" && path.size() > name.size()) {
    const std::string_view folder = path.substr(0, path.size() - name.size() - 1);
    const size_t slash = folder.rfind('/');
    name = slash == std::string_view::npos ? folder : folder.substr(slash + 1);
  }
  for (const ClassicFire& f : classic_fires()) {
    if (f.weapon == name) return &f;
  }
  return nullptr;
}

void classic_fire_frame(int frames, double since_s, int* a, int* b, double* t) {
  *a = *b = 0;
  *t = 0;
  if (frames < 2 || since_s < 0) return;
  const double at = since_s / kFrameSeconds;
  const auto k = int(at);
  if (k >= frames - 1) return;  // the firing frames are played out: at rest
  *a = 1 + k;
  *b = *a + 1 < frames ? *a + 1 : 0;
  *t = at - k;
}

void classic_stream_frame(int frames, double since_s, int* a, int* b, double* t) {
  *a = *b = 0;
  *t = 0;
  if (frames < 2 || since_s < 0) return;
  const double at = since_s / kFrameSeconds;
  const auto k = int(at);
  const int firing = frames - 1;
  *a = 1 + k % firing;
  *b = 1 + (k + 1) % firing;
  *t = at - k;
}

int classic_shot_barrel(const viewmodel::HeldModel& model, int frame) {
  // The frame's own barrel; a frame that shows none takes the next one that does.
  const int n = int(model.frames.size());
  for (int i = 0; i < n; ++i) {
    const int f = 1 + (std::max(frame, 1) - 1 + i) % std::max(n - 1, 1);
    const int b = viewmodel::barrel_of_frame(model, f);
    if (b >= 0) return b;
  }
  return -1;
}

std::vector<PackWeapon> pack_weapons(std::span<const uint8_t> pack,
                                     std::vector<std::string>* skipped) {
  std::vector<PackWeapon> out;
  vfs::Pak pak;
  std::string error;
  if (!vfs::read_pak(pack, &pak, &error)) {
    if (skipped) skipped->push_back(error);
    return out;
  }
  for (const vfs::PakEntry& e : pak.entries) {
    const std::string& p = e.path;
    if (p.rfind("progs/v_", 0) != 0 || p.size() < 4 || p.substr(p.size() - 4) != ".mdl") continue;
    PackWeapon w;
    w.name = p;
    if (!morph::read_model(vfs::pak_file(pack, e), p, &w.model, &error)) {
      if (skipped) skipped->push_back(error);
      continue;
    }
    out.push_back(std::move(w));
  }
  std::sort(out.begin(), out.end(),
            [](const PackWeapon& a, const PackWeapon& b) { return a.name < b.name; });
  return out;
}

}  // namespace ge::classic
