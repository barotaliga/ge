// Quake III Arena's flaming banner drawn on the CPU (q3_banner.hpp): the model placed and turned,
// each stage's coordinates worked out a vertex, the triangles projected and filled stage by stage.
//
// ge:summary Draws Quake III Arena's menu banner: projection, a material's stages, the fill
// ge:keywords q3-menu banner raster projection perspective additive stages scroll wave sway depth
// ge:keywords environment turbulence rotate
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>

#include "core/libm/libm.hpp"
#include "morph/model.hpp"
#include "shooters_edge/q3/menu/q3_banner.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace br = ge::brush;
namespace lm = ge::core::libm;

namespace {

constexpr double kPi = 3.14159265358979323846;

// A colour's share, 0 to 255, as its nearest byte.
uint8_t byte_of(float v) { return static_cast<uint8_t>(std::lround(v)); }
constexpr double kAhead = 300, kBelow = 32;            // where the model hangs from the eye
constexpr double kWide = 60, kHigh = 19.6875;          // the view, degrees
constexpr double kSway = 5, kSwayRound = 5 * 2 * kPi;  // degrees either way, seconds a round

float wrap(float v) { return v - std::floor(v); }
float turn_sine(double turns) { return static_cast<float>(lm::sin(turns * 2 * kPi)); }

// A wave now: its base alone when it has no cycle this draws (only the sine is asked of it).
float wave_now(const br::Wave& w, double t) {
  if (w.cycle != br::Cycle::sine) return w.base;
  return w.base + w.amplitude * turn_sine(w.phase + t * w.frequency);
}

// A stage's picture as the fill reads it: its size, whether both sides are powers of two (a wrap
// is then a mask), and its pixels.
struct Texels {
  const uint8_t* rgba = nullptr;
  int w = 0, h = 0;
  bool masked = false;
};
Texels texels_of(const ui::Image& img) {
  const auto power = [](int v) { return v > 0 && (v & (v - 1)) == 0; };
  return {img.rgba.data(), img.width, img.height, power(img.width) && power(img.height)};
}

// `tex`'s colour at (s, t) in pictures, repeating, between its four nearest pixels, each channel
// 0..255, added to `lit` times `bright`. The coordinates are kept within a few thousand pictures
// of zero by the stages' moves, so a fixed shift keeps them positive.
inline void add_colour(const Texels& tex, float s, float t, float bright, float lit[3]) {
  constexpr float kShift = 4096;
  const float x = (s + kShift) * static_cast<float>(tex.w) - 0.5f;
  const float y = (t + kShift) * static_cast<float>(tex.h) - 0.5f;
  const int ix = static_cast<int>(x), iy = static_cast<int>(y);
  const float ax = x - static_cast<float>(ix), ay = y - static_cast<float>(iy);
  int x0, x1, y0, y1;
  if (tex.masked) {
    x0 = ix & (tex.w - 1);
    x1 = (ix + 1) & (tex.w - 1);
    y0 = iy & (tex.h - 1);
    y1 = (iy + 1) & (tex.h - 1);
  } else {
    x0 = ix % tex.w;
    x1 = (ix + 1) % tex.w;
    y0 = iy % tex.h;
    y1 = (iy + 1) % tex.h;
  }
  const uint8_t* top = tex.rgba + static_cast<size_t>(y0) * static_cast<size_t>(tex.w) * 4;
  const uint8_t* low = tex.rgba + static_cast<size_t>(y1) * static_cast<size_t>(tex.w) * 4;
  const uint8_t* q00 = top + static_cast<size_t>(x0) * 4;
  const uint8_t* q10 = top + static_cast<size_t>(x1) * 4;
  const uint8_t* q01 = low + static_cast<size_t>(x0) * 4;
  const uint8_t* q11 = low + static_cast<size_t>(x1) * 4;
  const float k00 = (1 - ax) * (1 - ay) * bright, k10 = ax * (1 - ay) * bright;
  const float k01 = (1 - ax) * ay * bright, k11 = ax * ay * bright;
  for (int c = 0; c < 3; ++c)
    lit[c] += k00 * static_cast<float>(q00[c]) + k10 * static_cast<float>(q10[c]) +
              k01 * static_cast<float>(q01[c]) + k11 * static_cast<float>(q11[c]);
}

// A vertex's coordinates into a stage's picture at `t`: its own or the eye's mirror image, then
// the stage's moves in order.
std::array<float, 2> stage_coords(const Q3BannerLayer& layer, const float pos[3],
                                  const float normal[3], const float own[2], const float eye[3],
                                  double t) {
  float s = own[0], v = own[1];
  if (layer.mirrored) {
    float to_eye[3] = {eye[0] - pos[0], eye[1] - pos[1], eye[2] - pos[2]};
    const float far =
        std::sqrt(to_eye[0] * to_eye[0] + to_eye[1] * to_eye[1] + to_eye[2] * to_eye[2]);
    for (float& c : to_eye) c /= std::max(far, 1e-6f);
    const float facing = normal[0] * to_eye[0] + normal[1] * to_eye[1] + normal[2] * to_eye[2];
    s = 0.5f + (normal[1] * 2 * facing - to_eye[1]) * 0.5f;
    v = 0.5f - (normal[2] * 2 * facing - to_eye[2]) * 0.5f;
  }
  const auto affine = [&s, &v](float a, float b, float c, float d, float sx, float sy) {
    const float ns = s * a + v * c + sx, nv = s * b + v * d + sy;
    s = ns;
    v = nv;
  };
  for (const br::CoordMove& move : layer.moves) {
    switch (move.kind) {
      case br::MoveKind::none:
      case br::MoveKind::entity_translate:
        break;
      case br::MoveKind::transform:
        affine(move.matrix[0][0], move.matrix[0][1], move.matrix[1][0], move.matrix[1][1],
               move.translate[0], move.translate[1]);
        break;
      case br::MoveKind::scale:
        affine(move.scale[0], 0, 0, move.scale[1], 0, 0);
        break;
      case br::MoveKind::swap:  // s from t, t from 1 - s
        affine(0, -1, 1, 0, 0, 1);
        break;
      case br::MoveKind::scroll:
        affine(1, 0, 0, 1, wrap(move.scroll[0] * static_cast<float>(t)),
               wrap(move.scroll[1] * static_cast<float>(t)));
        break;
      case br::MoveKind::stretch: {
        const float now = wave_now(move.wave, t);
        const float p = 1.0f / (std::fabs(now) > 1e-6f ? now : 1e-6f);
        affine(p, 0, 0, p, 0.5f - 0.5f * p, 0.5f - 0.5f * p);
        break;
      }
      case br::MoveKind::rotate: {
        // Clockwise about the picture's middle.
        const double turns = -static_cast<double>(move.rotate_speed) * t / 360.0;
        const float sn = turn_sine(turns), cs = turn_sine(turns + 0.25);
        affine(cs, sn, -sn, cs, 0.5f - 0.5f * cs + 0.5f * sn, 0.5f - 0.5f * sn - 0.5f * cs);
        break;
      }
      case br::MoveKind::turbulence: {
        // Each coordinate swings with the vertex's place.
        const double now = move.wave.phase + t * move.wave.frequency;
        s += turn_sine((pos[0] + pos[2]) / 1024.0 + now) * move.wave.amplitude;
        v += turn_sine(pos[1] / 1024.0 + now) * move.wave.amplitude;
        break;
      }
    }
  }
  return {s, v};
}

struct Corner {
  float x = 0, y = 0, w = 0;  // the picture's px, and one over the distance ahead (0: behind)
};

}  // namespace

Q3BannerPose q3_banner_menu_pose(double t) {
  const double turn = (180 + kSway * lm::sin(t * 2 * kPi / kSwayRound)) * kPi / 180;
  const double c = lm::cos(turn), s = lm::sin(turn);
  Q3BannerPose pose;
  pose.origin[0] = kAhead, pose.origin[1] = 0, pose.origin[2] = -kBelow;
  // Turned round its upright: x to (c, s), y to (-s, c).
  pose.axis[0][0] = c, pose.axis[0][1] = s, pose.axis[0][2] = 0;
  pose.axis[1][0] = -s, pose.axis[1][1] = c, pose.axis[1][2] = 0;
  pose.axis[2][0] = 0, pose.axis[2][1] = 0, pose.axis[2][2] = 1;
  pose.reach_w = lm::tan(kWide * kPi / 360), pose.reach_h = lm::tan(kHigh * kPi / 360);
  return pose;
}

ui::Image draw_q3_banner(const Q3Banner& banner, int width, int height, double t) {
  return draw_q3_banner(banner, q3_banner_menu_pose(t), width, height, t);
}

ui::Image draw_q3_banner(const Q3Banner& banner, const Q3BannerPose& pose, int width, int height,
                         double t) {
  if (!banner.ready() || width <= 0 || height <= 0) return {};
  if (!(pose.reach_w > 0) || !(pose.reach_h > 0)) return {};
  const size_t count = banner.pos.size() / 3;
  const double half_w = width / 2.0, half_h = height / 2.0;
  const double(&ax)[3][3] = pose.axis;
  std::vector<Corner> corners(count);
  for (size_t i = 0; i < count; ++i) {
    const double mx = banner.pos[i * 3], my = banner.pos[i * 3 + 1], mz = banner.pos[i * 3 + 2];
    double e[3];
    for (int k = 0; k < 3; ++k)
      e[k] = pose.origin[k] + mx * ax[0][k] + my * ax[1][k] + mz * ax[2][k];
    if (e[0] < 1) continue;
    Corner& out = corners[i];
    out.w = static_cast<float>(1 / e[0]);
    out.x = static_cast<float>(half_w - e[1] / e[0] / pose.reach_w * half_w);
    out.y = static_cast<float>(half_h - e[2] / e[0] / pose.reach_h * half_h);
  }
  // The eye as the model sees it: the pose undone on the way from the model to the eye.
  float eye[3];
  for (int i = 0; i < 3; ++i) {
    const double len = ax[i][0] * ax[i][0] + ax[i][1] * ax[i][1] + ax[i][2] * ax[i][2];
    const double along =
        pose.origin[0] * ax[i][0] + pose.origin[1] * ax[i][1] + pose.origin[2] * ax[i][2];
    eye[i] = static_cast<float>(len > 0 ? -along / len : 0);
  }

  const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
  std::vector<float> sum(pixels * 3, 0.0f);
  std::vector<float> nearest(pixels, 0.0f);  // one over the distance of what covers a pixel
  std::vector<uint8_t> covered(pixels, 0);
  std::vector<float> coords;  // a stage's, two a vertex, each over the vertex's distance
  // Parts that cover first, then the light over them.
  for (const bool covering : {true, false}) {
    for (const Q3BannerPart& part : banner.parts) {
      if (part.layers.empty() || part.covers() != covering) continue;
      const size_t stages = part.layers.size();
      coords.assign(count * 2 * stages, 0.0f);
      std::vector<float> bright(stages, 1.0f), steps(stages * 2), now(stages * 2);
      std::vector<Texels> pictures(stages);
      for (size_t l = 0; l < stages; ++l) {
        const Q3BannerLayer& layer = part.layers[l];
        if (!layer.picture.empty()) pictures[l] = texels_of(layer.picture);
        if (layer.wave.cycle != br::Cycle::none)
          bright[l] = std::clamp(wave_now(layer.wave, t), 0.0f, 1.0f);
        for (size_t i = 0; i < count; ++i) {
          static constexpr float kToEye[3] = {-1, 0, 0};
          const float* n =
              banner.normal.size() == banner.pos.size() ? &banner.normal[i * 3] : kToEye;
          const std::array<float, 2> at =
              stage_coords(layer, &banner.pos[i * 3], n, &banner.st[i * 2], eye, t);
          coords[(l * count + i) * 2] = at[0] * corners[i].w;
          coords[(l * count + i) * 2 + 1] = at[1] * corners[i].w;
        }
      }
      const size_t end = std::min<size_t>(part.first + part.count, banner.idx.size());
      for (size_t f = part.first; f + 2 < end; f += 3) {
        const uint32_t ia = banner.idx[f], ib = banner.idx[f + 1], id = banner.idx[f + 2];
        if (ia >= count || ib >= count || id >= count) continue;
        const Corner& a = corners[ia];
        const Corner& b = corners[ib];
        const Corner& d = corners[id];
        if (a.w <= 0 || b.w <= 0 || d.w <= 0) continue;
        const float area = (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
        if (std::fabs(area) < 1e-6f) continue;
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, d.x}))));
        const int x1 = std::min(width - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, d.x}))));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, d.y}))));
        const int y1 = std::min(height - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, d.y}))));
        // Along a row every weight, the depth and each stage's coordinates over the depth
        // change by the same step a pixel.
        const float inv = 1.0f / area;
        const float da = -(d.y - b.y) * inv, db = -(a.y - d.y) * inv, dd = -da - db;
        const float dw = da * a.w + db * b.w + dd * d.w;
        for (size_t l = 0; l < stages; ++l) {
          const float* ca = &coords[(l * count + ia) * 2];
          const float* cb = &coords[(l * count + ib) * 2];
          const float* cd = &coords[(l * count + id) * 2];
          steps[l * 2] = da * ca[0] + db * cb[0] + dd * cd[0];
          steps[l * 2 + 1] = da * ca[1] + db * cb[1] + dd * cd[1];
        }
        for (int y = y0; y <= y1; ++y) {
          const float py = static_cast<float>(y) + 0.5f, px = static_cast<float>(x0) + 0.5f;
          float ka = ((b.x - px) * (d.y - py) - (d.x - px) * (b.y - py)) * inv;
          float kb = ((d.x - px) * (a.y - py) - (a.x - px) * (d.y - py)) * inv;
          float w = ka * a.w + kb * b.w + (1 - ka - kb) * d.w;
          for (size_t l = 0; l < stages; ++l) {
            const float* ca = &coords[(l * count + ia) * 2];
            const float* cb = &coords[(l * count + ib) * 2];
            const float* cd = &coords[(l * count + id) * 2];
            const float kd = 1 - ka - kb;
            now[l * 2] = ka * ca[0] + kb * cb[0] + kd * cd[0];
            now[l * 2 + 1] = ka * ca[1] + kb * cb[1] + kd * cd[1];
          }
          size_t at = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x0);
          for (int x = x0; x <= x1; ++x, ++at, ka += da, kb += db, w += dw) {
            const bool inside = ka >= 0 && kb >= 0 && ka + kb <= 1 && w >= nearest[at];
            if (inside) {
              const float far = 1.0f / w;
              float lit[3] = {0, 0, 0};
              for (size_t l = 0; l < stages; ++l) {
                if (pictures[l].rgba == nullptr) continue;
                if (!part.layers[l].adds) lit[0] = lit[1] = lit[2] = 0;
                add_colour(pictures[l], now[l * 2] * far, now[l * 2 + 1] * far, bright[l], lit);
              }
              float* out = &sum[at * 3];
              if (covering) {
                nearest[at] = w;
                covered[at] = 1;
                for (size_t ch = 0; ch < 3; ++ch) out[ch] = lit[ch];
              } else {
                for (size_t ch = 0; ch < 3; ++ch) out[ch] += lit[ch];
              }
            }
            for (size_t l = 0; l < stages * 2; ++l) now[l] += steps[l];
          }
        }
      }
    }
  }

  // What covers is solid; light alone is as opaque as its brightest part, coloured so that it and
  // what lies behind give the light back.
  ui::Image out;
  out.width = width;
  out.height = height;
  out.rgba.assign(pixels * 4, 0);
  for (size_t i = 0; i < pixels; ++i) {
    const float r = std::min(sum[i * 3], 255.0f), g = std::min(sum[i * 3 + 1], 255.0f);
    const float bl = std::min(sum[i * 3 + 2], 255.0f);
    const float top = covered[i] != 0 ? 255.0f : std::max({r, g, bl});
    if (top < 0.5f) continue;
    out.rgba[i * 4] = byte_of(r / top * 255.0f);
    out.rgba[i * 4 + 1] = byte_of(g / top * 255.0f);
    out.rgba[i * 4 + 2] = byte_of(bl / top * 255.0f);
    out.rgba[i * 4 + 3] = byte_of(top);
  }
  return out;
}

namespace {

// A material's stage as the drawer works it; nothing when the stage has no picture the files hold.
std::optional<Q3BannerLayer> layer_of(const Q3BannerPicture& picture, const br::Stage& stage) {
  const br::Layer& from = stage.layers[0];
  if (!stage.active || from.frames.empty()) return std::nullopt;
  Q3BannerLayer out;
  const br::Picture& named = from.frames.front();
  if (named.kind == br::PictureKind::file) {
    std::optional<ui::Image> img = picture(named.name);
    if (!img) return std::nullopt;
    out.picture = std::move(*img);
  } else {
    out.picture = ui::make_image(1, 1, ui::hex(0xffffff));
  }
  out.adds = stage.dst == br::Factor::one;
  out.mirrored = from.coords == br::CoordsFrom::environment;
  out.moves = from.moves;
  if (stage.colour == br::ColourFrom::wave) out.wave = stage.colour_wave;
  return out;
}

}  // namespace

Q3Banner q3_banner_of(const ge::morph::Model& model, const Q3BannerMaterial& material,
                      const Q3BannerPicture& picture, bool light_only) {
  Q3Banner out;
  if (model.frames.empty() || model.surfaces.empty()) return out;
  const ge::morph::Frame& frame = model.frames.front();
  out.pos = frame.positions;
  out.st = model.st;
  out.idx = model.indices;
  if (frame.packed_normals.size() * 3 == out.pos.size()) {
    out.normal.resize(out.pos.size());
    for (size_t i = 0; i < frame.packed_normals.size(); ++i)
      ge::morph::unpack_normal(frame.packed_normals[i], &out.normal[i * 3]);
  }
  for (const ge::morph::Surface& surface : model.surfaces) {
    if (surface.materials.empty()) continue;
    std::string name = surface.materials.front();
    if (const size_t dot = name.rfind('.'); dot != std::string::npos) name.resize(dot);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    Q3BannerPart part{surface.first_index, surface.index_count, {}};
    const br::Material* m = material(name);
    if (m != nullptr && m->scripted && !m->refused()) {
      for (const br::Stage& stage : m->stages) {
        if (std::optional<Q3BannerLayer> layer = layer_of(picture, stage))
          part.layers.push_back(std::move(*layer));
        if (m->combine != br::Combine::add || stage.layers[1].frames.empty() || part.layers.empty())
          continue;
        // A second layer added to the first: drawn as a stage of its own over it.
        br::Stage second = stage;
        second.layers[0] = stage.layers[1];
        if (std::optional<Q3BannerLayer> layer = layer_of(picture, second)) {
          layer->adds = part.layers.back().adds;
          part.layers.push_back(std::move(*layer));
        }
      }
    } else if (std::optional<ui::Image> img = picture(name + ".tga")) {
      part.layers.push_back({std::move(*img), false, false, {}, {}});
    }
    if (light_only && std::any_of(part.layers.begin(), part.layers.end(),
                                  [](const Q3BannerLayer& l) { return !l.adds; }))
      continue;
    if (!part.layers.empty()) out.parts.push_back(std::move(part));
  }
  return out;
}

}  // namespace shooters_edge::menu
