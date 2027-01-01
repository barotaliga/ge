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
#include "core/parallel.hpp"
#include "morph/model.hpp"
#include "shooters_edge/games/q3/menu/q3_banner.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace br = ge::bsp;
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

// A wave now: its base alone when it has no cycle, or a random one.
float wave_now(const br::Wave& w, double t) {
  const double turns = w.phase + t * w.frequency;
  const auto part = static_cast<float>(turns - std::floor(turns));
  float cycle = 0;
  switch (w.cycle) {
    case br::Cycle::sine:
      cycle = turn_sine(turns);
      break;
    case br::Cycle::square:
      cycle = part < 0.5F ? 1.0F : -1.0F;
      break;
    case br::Cycle::triangle:  // up to one, down through none to minus one, and back
      cycle = part < 0.25F ? 4 * part : part < 0.75F ? 2 - 4 * part : 4 * part - 4;
      break;
    case br::Cycle::saw:
      cycle = part;
      break;
    case br::Cycle::inverse_saw:
      cycle = 1 - part;
      break;
    case br::Cycle::none:
    case br::Cycle::noise:
      break;
  }
  return w.base + w.amplitude * cycle;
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

// `tex`'s colour and alpha at (s, t) in pictures, repeating, between its four nearest pixels, each
// channel 0..255. The coordinates are kept within a few thousand pictures
// of zero by the stages' moves, so a fixed shift keeps them positive.
inline void read_colour(const Texels& tex, float s, float t, float out[4]) {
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
  const float k00 = (1 - ax) * (1 - ay), k10 = ax * (1 - ay);
  const float k01 = (1 - ax) * ay, k11 = ax * ay;
  for (int c = 0; c < 4; ++c)
    out[c] = k00 * static_cast<float>(q00[c]) + k10 * static_cast<float>(q10[c]) +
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

// A stage's `colour` (0..255 and its alpha, read above) times `bright` laid on `lit` as it says.
inline void lay(const Q3BannerLayer& layer, const float colour[4], float bright, float lit[3]) {
  const float weight = layer.by_alpha ? colour[3] / 255.0F : 1.0F;
  const float keeps = layer.adds ? 1.0F : layer.by_alpha ? 1.0F - weight : 0.0F;
  for (int c = 0; c < 3; ++c) {
    if (layer.tints)
      lit[c] *= std::min(colour[c] * bright, 255.0F) / 255.0F;
    else
      lit[c] = lit[c] * keeps + colour[c] * bright * weight;
  }
}

// How many times halved a stage's picture is read: the copy whose texels come nearest to a
// pixel's size, by a triangle's corners on the screen and their coordinates over the distance.
size_t halvings(const Q3BannerLayer& layer, const std::array<const float*, 3>& at,
                const std::array<std::array<float, 3>, 3>& corner, float inv) {
  if (layer.smaller.empty()) return 0;
  float s[3], t[3];
  for (size_t i = 0; i < 3; ++i) {
    s[i] = at[i][0] / corner[i][2] * static_cast<float>(layer.picture.width);
    t[i] = at[i][1] / corner[i][2] * static_cast<float>(layer.picture.height);
  }
  const float x1 = corner[1][0] - corner[0][0], x2 = corner[2][0] - corner[0][0];
  const float y1 = corner[1][1] - corner[0][1], y2 = corner[2][1] - corner[0][1];
  const float s1 = s[1] - s[0], s2 = s[2] - s[0], t1 = t[1] - t[0], t2 = t[2] - t[0];
  const float sx = (s1 * y2 - s2 * y1) * inv, sy = (s2 * x1 - s1 * x2) * inv;
  const float tx = (t1 * y2 - t2 * y1) * inv, ty = (t2 * x1 - t1 * x2) * inv;
  // Halved once more each time the texels a pixel crosses pass the middle between two sizes.
  float crossed = std::max(sx * sx + tx * tx, sy * sy + ty * ty);
  size_t times = 0;
  while (crossed > 2 && times < layer.smaller.size()) crossed /= 4, ++times;
  return times;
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
  // The light on each vertex, over its distance too.
  std::vector<float> light(count, 0.0f);
  const bool normals = banner.normal.size() == banner.pos.size();
  double to_light[3] = {0, 0, 0};
  const double* tl = pose.to_light;
  const double away = std::sqrt(tl[0] * tl[0] + tl[1] * tl[1] + tl[2] * tl[2]);
  for (int i = 0; i < 3 && away > 0; ++i)
    to_light[i] = (tl[0] * ax[i][0] + tl[1] * ax[i][1] + tl[2] * ax[i][2]) / away;
  for (size_t i = 0; i < count; ++i) {
    double facing = 0;
    for (size_t k = 0; k < 3 && normals; ++k)
      facing += static_cast<double>(banner.normal[i * 3 + k]) * to_light[k];
    light[i] =
        (pose.ambient + pose.direct * static_cast<float>(std::max(0.0, facing))) * corners[i].w;
  }
  // Parts that cover first, then the light over them, a band of rows a thread: a row is worked out
  // alone, so the picture is the same for any number of bands.
  const auto draw_rows = [&](int top, int under) {
    std::vector<float> coords;  // a stage's, two a vertex, each over the vertex's distance
    for (const bool covering : {true, false}) {
      for (const Q3BannerPart& part : banner.parts) {
        if (part.layers.empty() || part.covers() != covering) continue;
        const size_t stages = part.layers.size();
        const size_t end = std::min<size_t>(part.first + part.count, banner.idx.size());
        if (part.first >= end) continue;
        // The points its triangles use: the rest need no coordinates.
        const auto [least, most] =
            std::minmax_element(banner.idx.begin() + part.first, banner.idx.begin() + end);
        const size_t from = *least, upto = std::min<size_t>(count, size_t{*most} + 1);
        coords.assign(count * 2 * stages, 0.0f);
        std::vector<float> bright(stages, 1.0f), steps(stages * 2), now(stages * 2);
        std::vector<Texels> pictures(stages);
        for (size_t l = 0; l < stages; ++l) {
          const Q3BannerLayer& layer = part.layers[l];
          if (layer.wave.cycle != br::Cycle::none)
            bright[l] = std::clamp(wave_now(layer.wave, t), 0.0f, 1.0f);
          bright[l] *= layer.gain;
          for (size_t i = from; i < upto; ++i) {
            static constexpr float kToEye[3] = {-1, 0, 0};
            const float* n = normals ? &banner.normal[i * 3] : kToEye;
            const std::array<float, 2> at =
                stage_coords(layer, &banner.pos[i * 3], n, &banner.st[i * 2], eye, t);
            coords[(l * count + i) * 2] = at[0] * corners[i].w;
            coords[(l * count + i) * 2 + 1] = at[1] * corners[i].w;
          }
        }
        for (size_t f = part.first; f + 2 < end; f += 3) {
          const uint32_t ia = banner.idx[f], ib = banner.idx[f + 1], id = banner.idx[f + 2];
          if (ia >= count || ib >= count || id >= count) continue;
          const Corner& a = corners[ia];
          const Corner& b = corners[ib];
          const Corner& d = corners[id];
          if (a.w <= 0 || b.w <= 0 || d.w <= 0) continue;
          const float area = (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
          if (std::fabs(area) < 1e-6f || (part.one_side && area > 0)) continue;
          const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, d.x}))));
          const int x1 =
              std::min(width - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, d.x}))));
          const int y0 = std::max(top, static_cast<int>(std::floor(std::min({a.y, b.y, d.y}))));
          const int y1 =
              std::min(under - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, d.y}))));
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
            const Q3BannerLayer& layer = part.layers[l];
            if (layer.picture.empty()) continue;
            const size_t times = halvings(
                layer, {ca, cb, cd}, {{{a.x, a.y, a.w}, {b.x, b.y, b.w}, {d.x, d.y, d.w}}}, inv);
            pictures[l] = texels_of(times == 0 ? layer.picture : layer.smaller[times - 1]);
          }
          const float dlight = da * light[ia] + db * light[ib] + dd * light[id];
          for (int y = y0; y <= y1; ++y) {
            const float py = static_cast<float>(y) + 0.5f, px = static_cast<float>(x0) + 0.5f;
            float ka = ((b.x - px) * (d.y - py) - (d.x - px) * (b.y - py)) * inv;
            float kb = ((d.x - px) * (a.y - py) - (a.x - px) * (d.y - py)) * inv;
            float w = ka * a.w + kb * b.w + (1 - ka - kb) * d.w;
            float shone = ka * light[ia] + kb * light[ib] + (1 - ka - kb) * light[id];
            for (size_t l = 0; l < stages; ++l) {
              const float* ca = &coords[(l * count + ia) * 2];
              const float* cb = &coords[(l * count + ib) * 2];
              const float* cd = &coords[(l * count + id) * 2];
              const float kd = 1 - ka - kb;
              now[l * 2] = ka * ca[0] + kb * cb[0] + kd * cd[0];
              now[l * 2 + 1] = ka * ca[1] + kb * cb[1] + kd * cd[1];
            }
            size_t at =
                static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x0);
            // The stretch of the row the three edges leave, a pixel wider each way: the test inside
            // settles its ends.
            float first = 0, last = static_cast<float>(x1 - x0);
            const auto edge = [&](float k, float step) {
              if (step > 0)
                first = std::max(first, -k / step - 1);
              else if (step < 0)
                last = std::min(last, -k / step + 1);
              else if (k < 0)
                last = -1;
            };
            edge(ka, da), edge(kb, db), edge(1 - ka - kb, dd);
            if (last < first) continue;
            const int skip = static_cast<int>(first);
            const auto over = static_cast<float>(skip);
            ka += over * da, kb += over * db, w += over * dw, shone += over * dlight;
            for (size_t l = 0; l < stages * 2; ++l) now[l] += over * steps[l];
            at += static_cast<size_t>(skip);
            for (int x = x0 + skip; x <= x0 + static_cast<int>(last);
                 ++x, ++at, ka += da, kb += db, w += dw, shone += dlight) {
              bool inside = ka >= 0 && kb >= 0 && ka + kb <= 1 && w >= nearest[at];
              if (inside) {
                const float far = 1.0f / w;
                float lit[3] = {0, 0, 0};
                for (size_t l = 0; l < stages; ++l) {
                  if (pictures[l].rgba == nullptr) continue;
                  float colour[4];
                  read_colour(pictures[l], now[l * 2] * far, now[l * 2 + 1] * far, colour);
                  if (l == 0 && part.cut && colour[3] < 127.5F) {
                    inside = false;
                    break;
                  }
                  const float by = part.layers[l].lit ? bright[l] * shone * far : bright[l];
                  lay(part.layers[l], colour, by, lit);
                }
                float* out = &sum[at * 3];
                if (!inside) {
                  // Cut away: what is behind shows.
                } else if (covering) {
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
  };
  ge::core::parallel_bands(static_cast<size_t>(height), [&](size_t first, size_t last) {
    draw_rows(static_cast<int>(first), static_cast<int>(last));
  });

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

// `layer`'s picture halved again and again, each pixel the mean of the four it stands for.
void halve(Q3BannerLayer& layer) {
  for (;;) {
    const ui::Image& from = layer.smaller.empty() ? layer.picture : layer.smaller.back();
    if (from.width <= 1 && from.height <= 1) return;
    ui::Image to;
    to.width = std::max(1, from.width / 2), to.height = std::max(1, from.height / 2);
    to.rgba.resize(static_cast<size_t>(to.width) * static_cast<size_t>(to.height) * 4);
    const auto at = [&from](int x, int y) {
      return &from.rgba[(static_cast<size_t>(std::min(y, from.height - 1)) *
                             static_cast<size_t>(from.width) +
                         static_cast<size_t>(std::min(x, from.width - 1))) *
                        4];
    };
    size_t o = 0;
    for (int y = 0; y < to.height; ++y)
      for (int x = 0; x < to.width; ++x) {
        const uint8_t* four[4] = {at(x * 2, y * 2), at(x * 2 + 1, y * 2), at(x * 2, y * 2 + 1),
                                  at(x * 2 + 1, y * 2 + 1)};
        for (int c = 0; c < 4; ++c)
          to.rgba[o++] =
              static_cast<uint8_t>((four[0][c] + four[1][c] + four[2][c] + four[3][c]) >> 2);
      }
    layer.smaller.push_back(std::move(to));
  }
}

// A material's stage as the drawer works it; nothing when the stage has no picture the files hold.
std::optional<Q3BannerLayer> layer_of(const Q3BannerPicture& picture, const br::Stage& stage,
                                      bool mipmaps) {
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
  out.by_alpha = stage.src == br::Factor::src_alpha;
  out.tints = (stage.src == br::Factor::dst_colour && stage.dst == br::Factor::zero) ||
              (stage.src == br::Factor::zero && stage.dst == br::Factor::src_colour);
  out.lit = stage.colour == br::ColourFrom::diffuse_light;
  switch (stage.colour) {  // the rest stand at half, which the screen brings back to one
    case br::ColourFrom::identity:
    case br::ColourFrom::exact_vertex:
    case br::ColourFrom::entity:
    case br::ColourFrom::constant:
      out.gain = 2;
      break;
    case br::ColourFrom::one_minus_entity:
    case br::ColourFrom::one_minus_vertex:
      out.gain = 0;
      break;
    default:
      break;
  }
  out.mirrored = from.coords == br::CoordsFrom::environment;
  out.moves = from.moves;
  if (stage.colour == br::ColourFrom::wave) out.wave = stage.colour_wave;
  if (mipmaps) halve(out);
  return out;
}

}  // namespace

Q3Banner q3_banner_of(const ge::morph::Model& model, const Q3BannerMaterial& material,
                      const Q3BannerPicture& picture, bool light_only,
                      const ge::morph::SkinFile* skin) {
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
    std::string name(ge::morph::surface_material(surface, skin, 0));
    if (name.empty()) continue;
    if (const size_t dot = name.rfind('.'); dot != std::string::npos) name.resize(dot);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    Q3BannerPart part{surface.first_index, surface.index_count, {}, false, true};
    const br::Material* m = material(name);
    if (m != nullptr && m->scripted && !m->refused()) {
      for (const br::Stage& stage : m->stages) {
        if (std::optional<Q3BannerLayer> layer = layer_of(picture, stage, !m->no_mipmaps))
          part.layers.push_back(std::move(*layer));
        if (m->combine != br::Combine::add || stage.layers[1].frames.empty() || part.layers.empty())
          continue;
        // A second layer added to the first: drawn as a stage of its own over it.
        br::Stage second = stage;
        second.layers[0] = stage.layers[1];
        if (std::optional<Q3BannerLayer> layer = layer_of(picture, second, !m->no_mipmaps)) {
          layer->adds = part.layers.back().adds;
          part.layers.push_back(std::move(*layer));
        }
      }
      part.one_side = m->cull == br::Cull::front;
      part.cut = !m->stages.empty() && m->stages[0].alpha_test != br::AlphaTest::none;
      // The first stage of a part that covers has nothing of its own under it.
      if (part.covers()) part.layers.front().by_alpha = part.layers.front().tints = false;
    } else if (std::optional<ui::Image> img = picture(name + ".tga")) {
      Q3BannerLayer alone;
      alone.picture = std::move(*img);
      alone.lit = true;
      halve(alone);
      part.layers.push_back(std::move(alone));
    }
    if (light_only && std::any_of(part.layers.begin(), part.layers.end(),
                                  [](const Q3BannerLayer& l) { return !l.adds; }))
      continue;
    if (!part.layers.empty()) out.parts.push_back(std::move(part));
  }
  return out;
}

}  // namespace shooters_edge::menu
